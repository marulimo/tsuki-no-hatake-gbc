#include <gb/gb.h>
#include "input.h"

// One producer (VBlank), one consumer (main); both indices are atomic bytes.
#define QUEUE_SIZE 64
#define SIZE_CHORD (J_START | J_SELECT)
static volatile uint8_t read_at, write_at;
static volatile uint8_t queue[QUEUE_SIZE];
static uint8_t held;
static volatile uint16_t frame;

static void push(uint8_t button) {
    uint8_t next = (write_at + 1u) & (QUEUE_SIZE - 1u);
    if (next == read_at) return;
    queue[write_at] = button;
    write_at = next;
}

static void input_vblank(void) {
    uint8_t now = joypad(), edge = now & ~held, button;
    held = now;
    ++frame;
    if ((now & SIZE_CHORD) == SIZE_CHORD && (edge & SIZE_CHORD)) {
        push(INPUT_RESIZE);
        edge &= ~SIZE_CHORD;
    }
    for (button = 1; edge && button; button <<= 1) {
        if (edge & button) push(button);
    }
}

void input_init(void) {
    add_VBL(input_vblank);
}

uint8_t input_peek(void) {
    return read_at == write_at ? 0 : queue[read_at];
}

bool input_pending(uint8_t button) {
    uint8_t at = read_at, end = write_at;
    while (at != end) {
        if (queue[at] == button) return true;
        at = (at + 1u) & (QUEUE_SIZE - 1u);
    }
    return false;
}

uint16_t input_frame(void) {
    uint16_t value;
    CRITICAL { value = frame; }
    return value;
}

uint8_t input_next(void) {
    uint8_t button = input_peek();
    if (button) read_at = (read_at + 1u) & (QUEUE_SIZE - 1u);
    return button;
}
