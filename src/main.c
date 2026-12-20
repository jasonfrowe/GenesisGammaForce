// Genesis Gamma Force: entry point (placeholder until the port begins).
#include <genesis.h>

int main(bool hardReset)
{
    JOY_setSupport(PORT_1, JOY_SUPPORT_6BTN);
    VDP_drawText("GENESIS GAMMA FORCE", 10, 12);
    VDP_drawText("PRESS START", 14, 15);

    char buf[24];
    while (TRUE)
    {
        const u16 pad = JOY_readJoypad(JOY_1);
        sprintf(buf, "PAD %04X", pad);
        VDP_drawText(buf, 16, 18);
        SYS_doVBlankProcess();
    }
    return 0;
}
