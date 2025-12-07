#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <stdint.h>

#define I2C_ADDR 0x08

typedef struct {
    volatile uint8_t *ddr;
    volatile uint8_t *port;
    uint8_t pin;
} Pin;


/* ---------------- BINARY HELPERS ---------------- */
uint8_t reverse_byte(uint8_t b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}

/* ---------------- PIN MAPPING ---------------- */
/*
  mcu pin    : B2|B3|B4|B5|C0|C1|C2|C3
  row/column : R1|C4|C6|R4|C1|R2|C7|C8
  matrix pin :  9|10|11|12|13|14|15|16
               _______________________
              | o  o  o  o  o  o  o  o|
              |                       |
              |                       |
              |                       |
              |                       |
              |                       |
              |                       |
              | o  o  o  o  o  o  o  o|
               _______________________
  matrix pin :  8| 7| 6| 5| 4| 3| 2| 1
  row/column : R3|R6|C5|R8|C3|C2|R7|R5
  mcu pin    : B1|B0|D7|D6|D5|D4|D3|D2
 
*/


Pin row_pins[8] = {
    {&DDRB, &PORTB, 2}, // Row 1 
    {&DDRC, &PORTC, 1}, // Row 2
    {&DDRB, &PORTB, 1}, // Row 3
    {&DDRB, &PORTB, 5}, // Row 4
    {&DDRD, &PORTD, 2}, // Row 5
    {&DDRB, &PORTB, 0}, // Row 6
    {&DDRD, &PORTD, 3}, // Row 7
    {&DDRD, &PORTD, 6}  // Row 8
};


Pin col_pins[8] = {
    {&DDRC, &PORTC, 0}, // Col 1
    {&DDRD, &PORTD, 4}, // Col 2
    {&DDRD, &PORTD, 5}, // Col 3
    {&DDRB, &PORTB, 3}, // Col 4
    {&DDRD, &PORTD, 7}, // Col 5
    {&DDRB, &PORTB, 4}, // Col 6
    {&DDRC, &PORTC, 2}, // Col 7
    {&DDRC, &PORTC, 3}  // Col 8
};

/* ---------------- FRAME BUFFER ---------------- */

/* Each bit = pixel (1 = ON) */
uint8_t fb[8] = {0};
volatile uint8_t fb_index = 0;
volatile uint8_t refresh_row = 0;
volatile uint8_t refresh_flag = 0;

/* ---------------- PIN HELPERS ---------------- */

static inline void pin_init(Pin p) {
    *(p.ddr) |= (1 << p.pin);
}

static inline void pin_high(Pin p) {
    *(p.port) |= (1 << p.pin);
}

static inline void pin_low(Pin p) {
    *(p.port) &= ~(1 << p.pin);
}

/* ---------------- MATRIX API ---------------- */

void matrix_init() {
    for (int i = 0; i < 8; i++) {
        pin_init(row_pins[i]);
        pin_init(col_pins[i]);
    }

    // Default: rows HIGH (off), columns LOW (off)
    for (int i = 0; i < 8; i++) {
        pin_high(row_pins[i]);   // row off
        pin_low(col_pins[i]);    // column off
    }

    //init timer
    TCCR0A = (1 << WGM01);           // CTC mode
    TCCR0B = (1 << CS02);            // 256 prescaler
    OCR0A = 180;
    TIMSK0 = (1 << OCIE0A);          // enable compare match interrupt
    
    sei(); // enable global interrupts
}

void matrix_set_pixel(uint8_t r, uint8_t c, uint8_t on) {
    if (r > 7 || c > 7) return;
    if (on)
        fb[r] |=  (1 << c);
    else
        fb[r] &= ~(1 << c);
}



ISR(TIMER0_COMPA_vect) {
    refresh_flag = 1;               // just mark that a row needs refresh
    refresh_row++;
    if(refresh_row >= 8) refresh_row = 0;
}

// ----- I2C (TWI) -----
void TWI_init_slave(uint8_t address) {
    TWAR = (address << 1);           // Set slave address
    TWCR = (1<<TWEN) | (1<<TWIE) | (1<<TWEA); // Enable TWI, interrupt, ACK
    sei();                            // Global interrupts
}

ISR(TWI_vect) {
    switch (TWSR & 0xF8) {

    case 0x60:  // SLA+W received
        fb_index = 0;
        TWCR = (1<<TWINT)|(1<<TWEA)|(1<<TWEN)|(1<<TWIE);
        break;

    case 0x80:  // data received
        if (fb_index < 8)
            fb[fb_index++] = TWDR;
        TWCR = (1<<TWINT)|(1<<TWEA)|(1<<TWEN)|(1<<TWIE);
        break;

    case 0xA0:  // STOP received
        TWCR = (1<<TWINT)|(1<<TWEA)|(1<<TWEN)|(1<<TWIE);
        break;

    default:
        TWCR = (1<<TWINT)|(1<<TWEA)|(1<<TWEN)|(1<<TWIE);
        break;
    }
}


/* ---------------- MAIN ---------------- */

int main() {
    matrix_init();
    TWI_init_slave(I2C_ADDR);


    while (1) {
        // Handle row refresh
        if(refresh_flag) {
            refresh_flag = 0;

            // Turn off all rows
            for (uint8_t rr = 0; rr < 8; rr++) pin_high(row_pins[rr]);
            // Turn off all columns
            for (uint8_t c = 0; c < 8; c++) pin_low(col_pins[c]);

            // Activate the row
            pin_low(row_pins[refresh_row]);

            // Light columns for this row
            uint8_t rowdata = reverse_byte(fb[refresh_row]);
            for (uint8_t c = 0; c < 8; c++)
                if (rowdata & (1 << c))
                    pin_high(col_pins[c]);
        }

        
    }

}
