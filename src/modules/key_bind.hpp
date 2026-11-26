#pragma once
#include <string>

namespace onyx {



enum class BindMode { Toggle = 0, Hold = 1 };
inline constexpr int bind_mode_count = 2;



class KeyBind {
    int key_ = -1;
    BindMode mode_ = BindMode::Toggle;
public:
    BindMode mode() const { return mode_; }
    bool holds() const { return mode_ == BindMode::Hold; }
    void set_mode(BindMode mode) { mode_ = mode; }

    bool set_mode(int mode) {
        if (mode < 0 || mode >= bind_mode_count) return false;
        mode_ = static_cast<BindMode>(mode);
        return true;
    }
    static bool valid_key(int key) {
        return key == 32 || key == 39 || (key >= 44 && key <= 57) || key == 59 || key == 61 ||
            (key >= 65 && key <= 93) || key == 96 || key == 161 || key == 162 ||
            (key >= 257 && key <= 269) || (key >= 280 && key <= 284) ||
            (key >= 290 && key <= 314) || (key >= 320 && key <= 336) ||
            (key >= 340 && key <= 348 && key != 344);
    }
    int key() const { return key_; }
    bool set(int key) {
        if (key != -1 && !valid_key(key)) return false;
        key_ = key; return true;
    }
    void clear() { key_ = -1; }
    bool matches(int key) const { return key_ != -1 && key_ == key; }
    std::string label() const {
        if (key_ == -1) return "None";
        if ((key_ >= 48 && key_ <= 57) || (key_ >= 65 && key_ <= 90)) return std::string(1, static_cast<char>(key_));
        if (key_ >= 290 && key_ <= 314) return "F" + std::to_string(key_ - 289);
        if (key_ >= 320 && key_ <= 329) return "Keypad " + std::to_string(key_ - 320);
        switch (key_) {
        case 32: return "Space"; case 39: return "Apostrophe";
        case 44: return "Comma"; case 45: return "Minus"; case 46: return "Period"; case 47: return "Slash";
        case 59: return "Semicolon"; case 61: return "Equal";
        case 91: return "Left Bracket"; case 92: return "Backslash"; case 93: return "Right Bracket";
        case 96: return "Grave Accent"; case 161: return "World 1"; case 162: return "World 2";
        case 257: return "Enter"; case 258: return "Tab"; case 259: return "Backspace";
        case 260: return "Insert"; case 261: return "Delete";
        case 262: return "Right"; case 263: return "Left"; case 264: return "Down"; case 265: return "Up";
        case 266: return "Page Up"; case 267: return "Page Down"; case 268: return "Home"; case 269: return "End";
        case 280: return "Caps Lock"; case 281: return "Scroll Lock"; case 282: return "Num Lock";
        case 283: return "Print Screen"; case 284: return "Pause";
        case 330: return "Keypad Decimal"; case 331: return "Keypad Divide";
        case 332: return "Keypad Multiply"; case 333: return "Keypad Subtract";
        case 334: return "Keypad Add"; case 335: return "Keypad Enter"; case 336: return "Keypad Equal";
        case 340: return "Left Shift"; case 341: return "Left Control"; case 342: return "Left Alt";
        case 343: return "Left Super"; case 345: return "Right Control"; case 346: return "Right Alt";
        case 347: return "Right Super"; case 348: return "Menu";
        default: return "None";
        }
    }
};
}
