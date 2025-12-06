#include <avr/io.h>
#include <util/delay.h>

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
uint8_t fb[8] = { 0b00111100, 0b01000010, 0b10100101, 0b10000001, 0b10100101, 0b10011001, 0b01000010, 0b00111100 };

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
}

void matrix_set_pixel(uint8_t r, uint8_t c, uint8_t on) {
    if (r > 7 || c > 7) return;
    if (on)
        fb[r] |=  (1 << c);
    else
        fb[r] &= ~(1 << c);
}


void matrix_refresh() {
    for (uint8_t r = 0; r < 8; r++) {

        // Turn all rows OFF
        for (uint8_t rr = 0; rr < 8; rr++)
            pin_high(row_pins[rr]);

        // Turn all columns OFF
        for (uint8_t c = 0; c < 8; c++)
            pin_low(col_pins[c]);

        // Activate this row (LOW = ON)
        pin_low(row_pins[r]);

        // Light each column (i noticed they are reversed on the matrix, maybe its the connection, anyway just reverse the byte)
        uint8_t rowdata = reverse_byte(fb[r]);
        for (uint8_t c = 0; c < 8; c++) {
            if (rowdata & (1 << c))
                pin_high(col_pins[c]);
        }

        _delay_us(500); // time ON for this row
    }
}

/* ---------------- MAIN TEST ---------------- */

int main() {
    matrix_init();


    while (1) {
        matrix_refresh(); // must run forever
    }
}

