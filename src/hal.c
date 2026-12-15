#include "target.h"
#include "hal.h"
#include "scan.h"
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/sleep.h>
#include <util/atomic.h>

#ifndef CUBE_UART
#define CUBE_UART 0
#endif

#define ADDRESS 0x07
#define OE_OFF      (1 << PB3)
#define MAIN_PULLUP (1 << PB4)
#define AUX_PULLUP  (1 << PD5)
#define STATUS_MASK (STATUS_RED | STATUS_GREEN | STATUS_PROGRAM)

static Display display;
static volatile uint16_t ticks;
static volatile uint8_t tick_ready;
static volatile uint8_t layer_mask;
static volatile uint8_t enabled_port;

#if CUBE_UART
/* Optional receive-only service port. A missing cable leaves RX idle high. */
static volatile uint8_t command;

static void init_uart(void)
{
    PORTD |= (1 << PD0);
#if CUBE_CLASSIC
    UBRRH = 0;
    UBRRL = 23; /* 38400 8N1 */
    UCSRA = 0;
    UCSRC = (1 << URSEL) | (1 << UCSZ1) | (1 << UCSZ0);
    UCSRB = (1 << RXEN) | (1 << RXCIE);
#else
    UBRR0 = 23;
    UCSR0A = 0;
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
    UCSR0B = (1 << RXEN0) | (1 << RXCIE0);
#endif
}

#if CUBE_CLASSIC
ISR(USART_RXC_vect)
{
    const uint8_t status = UCSRA;
    const uint8_t data = UDR;
    if (status & ((1 << FE) | (1 << DOR) | (1 << UPE))) return;
#else
ISR(USART0_RX_vect)
{
    const uint8_t status = UCSR0A;
    const uint8_t data = UDR0;
    if (status & ((1 << FE0) | (1 << DOR0) | (1 << UPE0))) return;
#endif
    if (data != '\r' && data != '\n') command = data;
}
#endif

uint8_t hal_command(void)
{
#if CUBE_UART
    uint8_t value;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        value = command;
        command = 0;
    }
    return value;
#else
    return 0;
#endif
}

static const uint8_t layer_bits[8] PROGMEM = {1, 2, 4, 8, 16, 32, 64, 128};
static const uint16_t top[CUBE_PLANES] PROGMEM = {
    SCAN_BLANK + SCAN_UNIT - 1,
#if CUBE_PLANES == 4
    SCAN_BLANK + SCAN_UNIT * 2 - 1,
    SCAN_BLANK + SCAN_UNIT * 4 - 1,
    SCAN_BLANK + SCAN_UNIT * 8 - 1
#endif
};

static void init_ports(void)
{
    /* Preload the inactive levels before making the pins outputs. */
    PORTB = OE_OFF | MAIN_PULLUP;
    DDRB = OE_OFF | ADDRESS;           /* PB5..7 remain inputs for ISP */
    PORTC = 0;
    /* JTAG owns PC2..5 after reset when JTAGEN is programmed. The JTD
       sequence requires two writes within four clocks, with IRQs masked. */
    const uint8_t jtd = HAL_JTAG_REG | (1 << JTD);
    HAL_JTAG_REG = jtd;
    HAL_JTAG_REG = jtd;
    DDRC = 0xff;
    PORTA = 0;
    DDRA = 0xff;
    PORTD = AUX_PULLUP;
    DDRD = STATUS_MASK;               /* PD0/1 reserved for UART */
}

static void init_scan(void)
{
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1 = 0;
    OCR1A = scan_top(0);
    OCR1B = UINT16_MAX;               /* no enable before the first load */
    HAL_FLAGS1 = (1 << OCF1A) | (1 << OCF1B);
    HAL_IRQ1 |= (1 << OCIE1A) | (1 << OCIE1B);
    TCCR1B = (1 << WGM12) | (1 << CS10);
}

static void init_tick(void)
{
    /* 14 745 600 / 1024 / 144 = 100 Hz */
    const uint8_t prescaler = (1 << CS22) | (1 << CS21) | (1 << CS20);
#if CUBE_CLASSIC
    TCCR2 = 0;
    TCNT2 = 0;
    OCR2 = 143;
    TIFR = (1 << OCF2);
    TIMSK |= (1 << OCIE2);           /* shared with Timer1 */
    TCCR2 = (1 << WGM21) | prescaler;
#else
    TCCR2B = 0;
    TCCR2A = (1 << WGM21);
    TCNT2 = 0;
    OCR2A = 143;
    TIFR2 = (1 << OCF2A);
    TIMSK2 = (1 << OCIE2A);
    TCCR2B = prescaler;
#endif
}

void hal_init(void)
{
    cli();
    init_ports();
#if CUBE_UART
    init_uart();
#endif
    scan_prepare(&display.page[0], 0);
    init_scan();
    init_tick();
    /* Idle is SM[2:0] = 000 on both families. Preserve JTD and unrelated bits. */
    HAL_SLEEP_REG &= (uint8_t)~((1 << SM2) | (1 << SM1) | (1 << SM0));
    sei();
}

/* Leaving address y clocks row y into the 574 on the rising edge.
   A cyclic Gray code changes just one input of the 138 on each transition.
   Address zero is both the start and the end of every transfer. */
static inline __attribute__((always_inline)) void load_rows(const uint8_t *row)
{
    const uint8_t base = OE_OFF | MAIN_PULLUP;
    PORTA = row[0]; PORTB = base | 1;
    PORTA = row[1]; PORTB = base | 3;
    PORTA = row[3]; PORTB = base | 2;
    PORTA = row[2]; PORTB = base | 6;
    PORTA = row[6]; PORTB = base | 7;
    PORTA = row[7]; PORTB = base | 5;
    PORTA = row[5]; PORTB = base | 4;
    PORTA = row[4]; PORTB = base;
}

ISR(TIMER1_COMPA_vect)
{
    PORTB |= OE_OFF;
    PORTC = 0;
    const uint8_t slot = display.slot;
    const uint8_t p = slot >> 3;
    const uint8_t z = slot & 7;
    const Page *page = scan_next(&display, slot);
    OCR1A = pgm_read_word(&top[p]);
    OCR1B = page->enable_at[p] + HAL_GATE_DELAY;
    /* Each successive slot is exactly eight bytes, including plane changes. */
    const uint8_t *bytes = (const uint8_t *)&page->frame;
    load_rows(bytes + (uint8_t)(slot * 8));
    layer_mask = page->enabled ? pgm_read_byte(&layer_bits[z]) : 0;
    enabled_port = page->enabled ? MAIN_PULLUP : MAIN_PULLUP | OE_OFF;
}

ISR(TIMER1_COMPB_vect)
{
    PORTC = layer_mask;
    PORTB = enabled_port;
}

ISR(HAL_TICK_VECT)
{
    ++ticks;
    tick_ready = 1;
}

uint16_t hal_wait_tick(void)
{
    /* SEI followed immediately by SLEEP prevents a lost wake-up. Timer1
       can wake the CPU too. It must not advance the animation clock. */
    cli();
    while (!tick_ready) {
        sleep_enable();
        sei();
        sleep_cpu();
        sleep_disable();
        cli();
    }
    tick_ready = 0;
    const uint16_t now = ticks;
    sei();
    return now;
}

uint8_t hal_buttons(void)
{
    return (uint8_t)(((PINB & MAIN_PULLUP) ? 0 : BUTTON_MAIN) |
                     ((PIND & AUX_PULLUP) ? 0 : BUTTON_AUX));
}

void hal_status(uint8_t mask)
{
    PORTD = (uint8_t)((PORTD & (uint8_t)~STATUS_MASK) | (mask & STATUS_MASK));
}

Frame *hal_acquire(void)
{
    Page *page;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        page = scan_acquire(&display);
    }
    return page ? &page->frame : NULL;
}

void hal_show(uint8_t brightness)
{
    Page *page = scan_acquire(&display);
    if (!page) return;
    scan_prepare(page, brightness);
    /* Publish only after every pixel and compare value is in SRAM. */
    __asm__ __volatile__ ("" ::: "memory");
    display.pending = 1;
}
