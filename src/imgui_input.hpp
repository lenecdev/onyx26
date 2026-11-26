#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "modules/module_manager.hpp"

namespace onyx {
inline ImGuiKey imgui_key(int key) {
    if (key >= 48 && key <= 57) return static_cast<ImGuiKey>(ImGuiKey_0 + key - 48);
    if (key >= 65 && key <= 90) return static_cast<ImGuiKey>(ImGuiKey_A + key - 65);
    if (key >= 290 && key <= 313) return static_cast<ImGuiKey>(ImGuiKey_F1 + key - 290);
    if (key >= 320 && key <= 329) return static_cast<ImGuiKey>(ImGuiKey_Keypad0 + key - 320);
    switch (key) {
    case 32: return ImGuiKey_Space;
    case 39: return ImGuiKey_Apostrophe;
    case 44: return ImGuiKey_Comma;
    case 45: return ImGuiKey_Minus;
    case 46: return ImGuiKey_Period;
    case 47: return ImGuiKey_Slash;
    case 59: return ImGuiKey_Semicolon;
    case 61: return ImGuiKey_Equal;
    case 91: return ImGuiKey_LeftBracket;
    case 92: return ImGuiKey_Backslash;
    case 93: return ImGuiKey_RightBracket;
    case 96: return ImGuiKey_GraveAccent;
    case 256: return ImGuiKey_Escape;
    case 257: return ImGuiKey_Enter;
    case 258: return ImGuiKey_Tab;
    case 259: return ImGuiKey_Backspace;
    case 260: return ImGuiKey_Insert;
    case 261: return ImGuiKey_Delete;
    case 262: return ImGuiKey_RightArrow;
    case 263: return ImGuiKey_LeftArrow;
    case 264: return ImGuiKey_DownArrow;
    case 265: return ImGuiKey_UpArrow;
    case 266: return ImGuiKey_PageUp;
    case 267: return ImGuiKey_PageDown;
    case 268: return ImGuiKey_Home;
    case 269: return ImGuiKey_End;
    case 280: return ImGuiKey_CapsLock;
    case 281: return ImGuiKey_ScrollLock;
    case 282: return ImGuiKey_NumLock;
    case 283: return ImGuiKey_PrintScreen;
    case 284: return ImGuiKey_Pause;
    case 330: return ImGuiKey_KeypadDecimal;
    case 331: return ImGuiKey_KeypadDivide;
    case 332: return ImGuiKey_KeypadMultiply;
    case 333: return ImGuiKey_KeypadSubtract;
    case 334: return ImGuiKey_KeypadAdd;
    case 335: return ImGuiKey_KeypadEnter;
    case 336: return ImGuiKey_KeypadEqual;
    case 340: return ImGuiKey_LeftShift;
    case 341: return ImGuiKey_LeftCtrl;
    case 342: return ImGuiKey_LeftAlt;
    case 343: return ImGuiKey_LeftSuper;
    case 344: return ImGuiKey_RightShift;
    case 345: return ImGuiKey_RightCtrl;
    case 346: return ImGuiKey_RightAlt;
    case 347: return ImGuiKey_RightSuper;
    case 348: return ImGuiKey_Menu;
    default: return ImGuiKey_None;
    }
}





inline void apply_imgui_input(ImGuiIO& io, uint32_t width, uint32_t height, const OnyxInput* input,
                              ModuleManager* modules = nullptr, bool extra_surface = false) {
    const float scale = input && input->gui_scale > 0 ? input->gui_scale : 1;
    io.DisplaySize = ImVec2(width / scale, height / scale);
    io.DisplayFramebufferScale = ImVec2(scale, scale);
    if (!input || !input->input_active || (!input->menu_visible && !extra_surface)) {
        if (modules) modules->cancel_binding();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.AddFocusEvent(false);
        return;
    }
    io.AddFocusEvent(true);
    io.AddMousePosEvent(input->mouse_x / scale, input->mouse_y / scale);
    if (!input->event_input) {
        io.AddMouseButtonEvent(0, input->mouse_left != 0);
        io.AddMouseButtonEvent(1, input->mouse_right != 0);
    }
    io.AddMouseWheelEvent(input->wheel_x, input->wheel_y);
    for (uint32_t i = 0; i < input->event_count; ++i) {
        const auto& event = input->events[i];


        if (modules && event.type == 1 && modules->key_event(event.code, event.down ? 1 : 0, true, false, true)) continue;
        if (event.type != 2) {
            io.AddKeyEvent(ImGuiMod_Shift, (event.modifiers & 1) != 0);
            io.AddKeyEvent(ImGuiMod_Ctrl, (event.modifiers & 2) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (event.modifiers & 4) != 0);
            io.AddKeyEvent(ImGuiMod_Super, (event.modifiers & 8) != 0);
        }
        if (event.type == 0 && event.code >= 0 && event.code < 5)
            io.AddMouseButtonEvent(event.code, event.down != 0);
        else if (event.type == 1) {
            auto key = imgui_key(event.code);
            if (key != ImGuiKey_None) io.AddKeyEvent(key, event.down != 0);
        } else if (event.type == 2 && event.code > 0 && event.code <= 0x10ffff &&
                   (event.code < 0xd800 || event.code > 0xdfff)) io.AddInputCharacter(event.code);
    }
}
}
