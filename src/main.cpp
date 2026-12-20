#include <xtl.h>
#include "ui.h"

void __cdecl main() {
    if (!InitUI()) return;

    XINPUT_STATE state;
    WORD prevButtons = 0;
    DWORD lastStickMove = 0;

    while (true) {
        for (DWORD u = 0; u < 4; ++u) {
            if (XInputGetState(u, &state) == ERROR_SUCCESS) {
                WORD cur = state.Gamepad.wButtons;
                WORD pressed = (WORD)(cur & ~prevButtons);
                prevButtons = cur;

                if ((cur & XINPUT_GAMEPAD_LEFT_SHOULDER) &&
                    (cur & XINPUT_GAMEPAD_RIGHT_SHOULDER) &&
                    (cur & XINPUT_GAMEPAD_START)) {
                    goto exit_app;
                }

                DWORD now = GetTickCount();
                if (now - lastStickMove > 170) {
                    if (state.Gamepad.sThumbLY > 16000)       { pressed |= XINPUT_GAMEPAD_DPAD_UP;    lastStickMove = now; }
                    else if (state.Gamepad.sThumbLY < -16000) { pressed |= XINPUT_GAMEPAD_DPAD_DOWN;  lastStickMove = now; }
                    else if (state.Gamepad.sThumbLX < -16000) { pressed |= XINPUT_GAMEPAD_DPAD_LEFT;  lastStickMove = now; }
                    else if (state.Gamepad.sThumbLX > 16000)  { pressed |= XINPUT_GAMEPAD_DPAD_RIGHT; lastStickMove = now; }
                }

                int reqKbd = 0;
                HandleUIInput(cur, pressed, &reqKbd);
                break;
            }
        }
        RenderUI();
        Sleep(16);
    }

exit_app:
    CloseUI();
}
