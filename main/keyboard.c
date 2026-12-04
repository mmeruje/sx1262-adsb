/* TCA8418 keyboard on the Cardputer ADV. Poll the event FIFO and translate
 * the ADV matrix back to the 4x14 logical layout shared with Cardputer. */
#include "board.h"
#include "keyboard.h"
#include "i2c_bus.h"

enum {
    TCA_ADDR=0x34,
    REG_CFG=0x01, REG_INT_STAT=0x02, REG_KEY_LCK_EC=0x03, REG_KEY_EVENT_A=0x04,
    REG_KEY_EVENT_J=0x0d, REG_GPIO_INT_EN_1=0x1a, REG_KP_GPIO_1=0x1d,
    REG_KP_GPIO_2=0x1e, REG_KP_GPIO_3=0x1f, REG_GPI_EM_1=0x20,
    REG_GPI_EM_2=0x21, REG_GPI_EM_3=0x22, REG_GPIO_DIR_1=0x23,
    REG_GPIO_DIR_2=0x24, REG_GPIO_DIR_3=0x25, REG_GPIO_INT_LVL_1=0x26,
    REG_GPIO_INT_LVL_2=0x27, REG_GPIO_INT_LVL_3=0x28,
    REG_GPIO_INT_EN_2=0x1b, REG_GPIO_INT_EN_3=0x1c,
};

static bool ready;

static esp_err_t reg_write(uint8_t reg, uint8_t value) {
    uint8_t bytes[2]={reg,value};
    return i2c_bus_write(TCA_ADDR,bytes,sizeof(bytes));
}

static esp_err_t reg_read(uint8_t reg, uint8_t *value) {
    return i2c_bus_read(TCA_ADDR,reg,value,1);
}

/* The ADV is an 8x10 keypad matrix. Launcher maps its raw key value onto the
 * original Cardputer's 4x14 logical layout with this same arithmetic. */
static bool raw_to_rc(uint8_t value, uint8_t *row, uint8_t *col) {
    unsigned u=value%10, t=value/10;
    if (u<1 || u>8 || t>6) return false;
    unsigned u0=u-1;
    *row=u0 & 3;
    *col=(t<<1) | (u0>>2);
    return *row<4 && *col<14;
}

static unsigned event_for(uint8_t row, uint8_t col) {
    if (row==0 && (col==0 || col==13)) return KB_SETTINGS; /* ` and Backspace */
    if (row==2 && col==3) return KB_SETTINGS;              /* s */
    if (row==2 && col==10) return KB_LIVE;                 /* l */
    if (row==3 && col==8) return KB_NEXT;                  /* n */
    if (row==2 && col==11) return KB_PREV;                 /* ; up */
    if (row==3 && col==10) return KB_PREV;                 /* , left */
    if (row==3 && col==11) return KB_NEXT;                 /* . down */
    if (row==3 && col==12) return KB_NEXT;                 /* / right */
    if (row==3 && col==13) return KB_LIVE;                 /* space */
    return 0;
}

bool keyboard_init(void) {
    uint8_t value;
    if (i2c_bus_init()!=ESP_OK) return false;
    if (reg_read(REG_CFG,&value)!=ESP_OK) return false;

    static const uint8_t init[][2] = {
        {REG_GPIO_DIR_1,0x00}, {REG_GPIO_DIR_2,0x00}, {REG_GPIO_DIR_3,0x00},
        {REG_GPI_EM_1,0xff}, {REG_GPI_EM_2,0xff}, {REG_GPI_EM_3,0xff},
        {REG_GPIO_INT_LVL_1,0x00}, {REG_GPIO_INT_LVL_2,0x00}, {REG_GPIO_INT_LVL_3,0x00},
        {REG_GPIO_INT_EN_1,0xff}, {REG_GPIO_INT_EN_2,0xff}, {REG_GPIO_INT_EN_3,0xff},
        {REG_KP_GPIO_1,0x7f},   /* 7 rows */
        {REG_KP_GPIO_2,0xff},   /* 8 columns */
        {REG_KP_GPIO_3,0x00},
    };
    for (unsigned i=0; i<sizeof(init)/sizeof(init[0]); i++)
        if (reg_write(init[i][0],init[i][1])!=ESP_OK) return false;

    for (unsigned i=0; i<REG_KEY_EVENT_J-REG_KEY_EVENT_A+1; i++) {
        if (reg_read(REG_KEY_EVENT_A,&value)!=ESP_OK) return false;
        if (!value) break;
    }
    reg_write(REG_INT_STAT,3);

    if (reg_read(REG_CFG,&value)!=ESP_OK) return false;
    if (reg_write(REG_CFG,value|0x03)!=ESP_OK) return false;
    ready=true;
    return true;
}

void keyboard_poll(KeyboardState *state, int64_t now) {
    (void)now;
    if (!ready) return;
    uint8_t count;
    if (reg_read(REG_KEY_LCK_EC,&count)!=ESP_OK) { ready=false; return; }
    count &= 0x0f;
    for (unsigned i=0; i<count; i++) {
        uint8_t event;
        if (reg_read(REG_KEY_EVENT_A,&event)!=ESP_OK) { ready=false; return; }
        if (!event) break;
        bool pressed=event&0x80;
        uint8_t value=event&0x7f;
        if (value>0x50) continue;           /* GPIO event, not a key. */
        uint8_t row,col;
        if (!raw_to_rc(value,&row,&col)) continue;
        if (row==2 && col==13) { state->enter=pressed; continue; }
        if (pressed) state->events |= event_for(row,col);
    }
    reg_write(REG_INT_STAT,3);
}
