/* Prints what every controller, keyboard and mouse does to the debug console (TTY: ps3load's log, RPCS3's TTY.log).
 * Hold START for two seconds to leave; it also ends by itself after a minute. */
#include <stdio.h>
#include <unistd.h>
#include <input_ps3.h>

int main(void)
{
    int home = 0;
    if (INPUT_Init() < 0) {
        printf("padtest: no controllers\n");
        return 1;
    }
    printf("padtest: %s confirms\n", INPUT_ConfirmIsCross() ? "Cross" : "Circle");
    for (int frame = 0; frame < 60 * 60 && home < 120; frame++) {
        INPUT_Update();
        uint32_t down = INPUT_ButtonsDown();
        home = INPUT_ButtonsHeld() & WPAD_BUTTON_HOME ? home + 1 : 0;
        if (down) printf("%-10s down %08x\n", INPUT_Source(), (unsigned)down);
        for (int i = 0; frame % 60 == 0 && i < INPUT_DeviceCount(); i++) {
            input_device d;
            if (INPUT_DeviceGet(i, &d))
                printf("%d %-14s raw %04x  L %5.2f %5.2f  R %5.2f %5.2f  L2 %.2f R2 %.2f\n", d.port, d.name,
                       (unsigned)d.raw, d.lx, d.ly, d.rx, d.ry, d.lt, d.rt);
        }
        input_key_event k;
        while (INPUT_KeyPop(&k))
            printf("key %02x '%c'\n", k.code, k.ch ? k.ch : ' ');
        fflush(stdout);
        usleep(16667);
    }
    INPUT_Shutdown();
    printf("PADTEST-DONE\n");
    return 0;
}
