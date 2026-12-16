#include <switch.h>
#include <stdio.h>
#include "diaglog.h"
#define LOG "sdmc:/switch/duallink-boot.log"
int main(void) {
    diag_begin(LOG);
    diag_log(LOG,"main entered");
    consoleInit(NULL);
    diag_log(LOG,"consoleInit returned");
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    diag_log(LOG,"pad ready; applet type %d", (int)appletGetAppletType());
    printf("DualLink 0.2.1 - boot test\n\n"
           "Boot OK. No network services used.\n"
           "Applet type: %d\n"
           "A: confirm input   +: exit\n", (int)appletGetAppletType());
    consoleUpdate(NULL);
    diag_log(LOG,"first consoleUpdate returned");
    bool pressed=false;
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 keys=padGetButtonsDown(&pad);
        if (keys&HidNpadButton_Plus) break;
        if ((keys&HidNpadButton_A) && !pressed) {
            pressed=true;
            printf("\nA detected. Input OK.\n");
            diag_log(LOG,"A detected");
        }
        consoleUpdate(NULL);
    }
    diag_log(LOG,"main loop ended");
    consoleExit(NULL);
    return 0;
}
