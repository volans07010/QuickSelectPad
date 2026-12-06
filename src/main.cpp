// QuickSelectPad: reads an Xbox controller (XInput) and tells the QuickSelect Papyrus script
// about every button press and release, using SKSE mod events.
//
//   "QS_PadDown"  numArg = button code      "QS_PadUp"  numArg = button code
//
// Button codes (the same numbers Skyrim uses for gamepad buttons):
//   266 D-pad up    267 D-pad down   268 D-pad left   269 D-pad right
//   270 Start       271 Back         272 L3           273 R3
//   274 LB          275 RB           276 A            277 B
//   278 X           279 Y            280 LT           281 RT
// Extra codes for the left stick, treated like buttons:
//   290 stick left  291 stick right  292 stick up     293 stick down

#include "pch.h"

// Windows types (DWORD, LoadLibrary ...) are not pulled in by the library, so add them here.
#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#	define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    // Same memory layout as Windows' XINPUT_STATE, declared here so no extra header is needed.
    struct PadState
    {
        DWORD packet;
        WORD  buttons;
        BYTE  leftTrigger;
        BYTE  rightTrigger;
        SHORT lx;
        SHORT ly;
        SHORT rx;
        SHORT ry;
    };

    using GetStateFn = DWORD(WINAPI*)(DWORD, PadState*);

    constexpr int kBase = 266;
    constexpr int kStickLeft = 290;
    constexpr int kStickRight = 291;
    constexpr int kStickUp = 292;
    constexpr int kStickDown = 293;
    constexpr int kCodeCount = 28;  // 266 .. 293

    void Send(const char* a_event, int a_code)
    {
        const std::string name{ a_event };
        SKSE::GetTaskInterface()->AddTask([name, a_code]() {
            SKSE::ModCallbackEvent ev{ name.c_str(), "", static_cast<float>(a_code), nullptr };
            SKSE::GetModCallbackEventSource()->SendEvent(&ev);
        });
    }

    bool WantsRepeat(int a_code)
    {
        // LB, RB and the stick's left / right keep firing while held, so you can scroll quickly
        return a_code == 274 || a_code == 275 || a_code == kStickLeft || a_code == kStickRight;
    }

    void PollLoop()
    {
        GetStateFn getState = nullptr;
        if (HMODULE lib = ::LoadLibraryW(L"xinput1_4.dll")) {
            getState = reinterpret_cast<GetStateFn>(::GetProcAddress(lib, "XInputGetState"));
        }
        if (!getState) {
            if (HMODULE lib = ::LoadLibraryW(L"xinput9_1_0.dll")) {
                getState = reinterpret_cast<GetStateFn>(::GetProcAddress(lib, "XInputGetState"));
            }
        }
        if (!getState) {
            return;
        }

        bool down[kCodeCount]{};
        std::chrono::steady_clock::time_point nextRepeat[kCodeCount]{};

        while (true) {
            PadState state{};
            bool connected = false;
            for (DWORD pad = 0; pad < 4; ++pad) {
                PadState tmp{};
                if (getState(pad, &tmp) == 0) {  // 0 = ERROR_SUCCESS
                    state = tmp;
                    connected = true;
                    break;
                }
            }

            bool now[kCodeCount]{};
            if (connected) {
                // buttons: bit 0..9 -> 266..275 (D-pad, start, back, sticks, LB, RB)
                for (int bit = 0; bit < 10; ++bit) {
                    now[bit] = (state.buttons & (1 << bit)) != 0;
                }
                // A, B, X, Y are bits 12..15 -> 276..279
                for (int bit = 12; bit < 16; ++bit) {
                    now[10 + (bit - 12)] = (state.buttons & (1 << bit)) != 0;
                }
                now[280 - kBase] = state.leftTrigger > 100;
                now[281 - kBase] = state.rightTrigger > 100;
                now[kStickLeft - kBase] = state.lx < -16000;
                now[kStickRight - kBase] = state.lx > 16000;
                now[kStickUp - kBase] = state.ly > 16000;
                now[kStickDown - kBase] = state.ly < -16000;
            }

            const auto time = std::chrono::steady_clock::now();
            for (int i = 0; i < kCodeCount; ++i) {
                const int code = kBase + i;
                if (now[i] && !down[i]) {
                    down[i] = true;
                    Send("QS_PadDown", code);
                    nextRepeat[i] = time + 350ms;
                } else if (!now[i] && down[i]) {
                    down[i] = false;
                    Send("QS_PadUp", code);
                } else if (now[i] && WantsRepeat(code) && time >= nextRepeat[i]) {
                    Send("QS_PadDown", code);
                    nextRepeat[i] = time + 160ms;
                }
            }

            std::this_thread::sleep_for(8ms);
        }
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_msg)
    {
        if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
            std::thread(PollLoop).detach();
        }
    }
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    return true;
}
