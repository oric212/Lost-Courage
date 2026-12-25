// The virtual-key codes the menus and the settings file name keys by. They are Windows' numbers, so that a settings file
// means the same keys on both systems; linux/desktop.cpp knows which key of the keyboard each one is.
#pragma once

enum KeyCode : unsigned {
    VK_BACK=0x08,VK_TAB=0x09,VK_RETURN=0x0D,VK_SHIFT=0x10,VK_CONTROL=0x11,VK_MENU=0x12,VK_ESCAPE=0x1B,VK_SPACE=0x20,
    VK_PRIOR=0x21,VK_NEXT=0x22,VK_LEFT=0x25,VK_UP=0x26,VK_RIGHT=0x27,VK_DOWN=0x28,VK_INSERT=0x2D,
    VK_NUMPAD0=0x60,VK_NUMPAD9=0x69,VK_SUBTRACT=0x6D,VK_DECIMAL=0x6E,VK_OEM_MINUS=0xBD,VK_OEM_PERIOD=0xBE,
};
