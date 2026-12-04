#include <gb/gb.h>
#include "input.h"
#include "audio.h"

// One producer (VBlank), one consumer (main); both indices are atomic bytes.
#define QUEUE_SIZE 64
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
    // A timer tick may fall anywhere in the frame, including in this callback.
    enable_interrupts();
    uint8_t now = joypad(), edge = now & ~held, button;
    held = now;
    ++frame;
    for (button = 1; edge && button; button <<= 1) {
        if (edge & button) push(button);
    }
    audio_tick();
    disable_interrupts();
}

void input_init(void) {
    add_VBL(input_vblank);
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
    uint8_t button;
    while (read_at != write_at) {
        button = queue[read_at];
        read_at = (read_at + 1u) & (QUEUE_SIZE - 1u);
        if (button) return button;
    }
    return 0;
}

void input_discard(void) {
    read_at = write_at;
}

void input_discard_button(uint8_t button) {
    uint8_t at = read_at, end = write_at;
    while (at != end) {
        if (queue[at] == button) queue[at] = 0;
        at = (at + 1u) & (QUEUE_SIZE - 1u);
    }
}
