#pragma once
#define IDI_APP 1
#define IDD_SETTINGS 2

// What can be asked for: from the tray menu, a shortcut, or the control with the same number in the settings window.
#define kPause 100
#define kStartup 101
#define kExit 102
#define kBlur 103
#define kGestures 104
#define kAllowVanish 105
#define kAllowApplause 106
#define kAllowZoom 107
#define kAllowConfetti 108
#define kAllowHearts 109
#define kVanish 110
#define kFreeze 111
#define kReset 112
#define kConfetti 113
#define kHearts 114
#define kExplain 117
#define kLookDaily 120
#define kInstallUpdate 121
#define kLookNow 122
#define kOpenSettings 123
#define kApplause 124
#define kChoosePicture 125
#define kBlurNow 126       // until MoleCam closes. kBlur is what it starts with
#define kFirstExit 140    // and the ways of going after it, in the order of Exit
#define kFirstAfter 150   // and what others see after it, in the order of After
#define kFirstCamera 1000  // the list of webcams. 1000 itself is Automatic

#define IDC_STATUS 200
#define IDC_VERSION 201
#define IDC_KEY_VANISH 202
#define IDC_KEY_FREEZE 203
#define IDC_KEY_RESET 204
#define IDC_EXIT 205
#define IDC_AFTER 206
#define IDC_AFTER_NOTE 207
