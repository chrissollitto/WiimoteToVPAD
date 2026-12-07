#include <wups.h>
#include <wups/config.h>
#include <wups/storage.h>
#include <wups/config/WUPSConfigItem.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config/WUPSConfigItemIntegerRange.h>
#include <wups/config/WUPSConfigItemMultipleValues.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <notifications/notifications.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <span>

WUPS_PLUGIN_NAME("WiimoteToVPAD");
WUPS_PLUGIN_DESCRIPTION("Maps synced Wii Remote + Nunchuk IR, 360 stick, MotionPlus gyro, and configurable buttons to Wii U GamePad");
WUPS_PLUGIN_VERSION("v2.0.0");
WUPS_PLUGIN_AUTHOR("Custom");
WUPS_PLUGIN_LICENSE("GPL");

WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("WiimoteToVPAD");

enum AimMode {
    MODE_IR_TO_TOUCH = 0,
    MODE_IR_TO_GYRO  = 1
};

enum WiimoteInputId : int32_t {
    INPUT_NONE          = 0,
    INPUT_WIIMOTE_A     = 1,
    INPUT_WIIMOTE_B     = 2,
    INPUT_WIIMOTE_1     = 3,
    INPUT_WIIMOTE_2     = 4,
    INPUT_WIIMOTE_PLUS  = 5,
    INPUT_WIIMOTE_MINUS = 6,
    INPUT_WIIMOTE_UP    = 7,
    INPUT_WIIMOTE_DOWN  = 8,
    INPUT_WIIMOTE_LEFT  = 9,
    INPUT_WIIMOTE_RIGHT = 10,
    INPUT_NUNCHUK_Z     = 11,
    INPUT_NUNCHUK_C     = 12
};

enum VpadTargetIndex : size_t {
    TARGET_A = 0,
    TARGET_B,
    TARGET_X,
    TARGET_Y,
    TARGET_L,
    TARGET_R,
    TARGET_ZL,
    TARGET_ZR,
    TARGET_L3,
    TARGET_R3,
    TARGET_PLUS,
    TARGET_MINUS,
    TARGET_COUNT
};

struct VpadTargetDef {
    const char *key;
    const char *label;
    uint32_t vpadMask;
    int32_t defaultInput;
};

static constexpr VpadTargetDef kTargetDefs[TARGET_COUNT] = {
    {"btn_A",     "GamePad A",     VPAD_BUTTON_A,       INPUT_WIIMOTE_A},
    {"btn_B",     "GamePad B",     VPAD_BUTTON_B,       INPUT_WIIMOTE_PLUS},
    {"btn_X",     "GamePad X",     VPAD_BUTTON_X,       INPUT_NONE},
    {"btn_Y",     "GamePad Y",     VPAD_BUTTON_Y,       INPUT_WIIMOTE_MINUS},
    {"btn_L",     "GamePad L",     VPAD_BUTTON_L,       INPUT_NUNCHUK_C},
    {"btn_R",     "GamePad R",     VPAD_BUTTON_R,       INPUT_NONE},
    {"btn_ZL",    "GamePad ZL",    VPAD_BUTTON_ZL,      INPUT_NUNCHUK_Z},
    {"btn_ZR",    "GamePad ZR",    VPAD_BUTTON_ZR,      INPUT_WIIMOTE_B},
    {"btn_L3",    "GamePad L3",    VPAD_BUTTON_STICK_L, INPUT_NONE},
    {"btn_R3",    "GamePad R3",    VPAD_BUTTON_STICK_R, INPUT_NONE},
    {"btn_PLUS",  "GamePad +",     VPAD_BUTTON_PLUS,    INPUT_WIIMOTE_1},
    {"btn_MINUS", "GamePad -",     VPAD_BUTTON_MINUS,   INPUT_WIIMOTE_2}
};

static int32_t sButtonMappings[TARGET_COUNT] = {
    INPUT_WIIMOTE_A,
    INPUT_WIIMOTE_PLUS,
    INPUT_NONE,
    INPUT_WIIMOTE_MINUS,
    INPUT_NUNCHUK_C,
    INPUT_NONE,
    INPUT_NUNCHUK_Z,
    INPUT_WIIMOTE_B,
    INPUT_NONE,
    INPUT_NONE,
    INPUT_WIIMOTE_1,
    INPUT_WIIMOTE_2
};

static int32_t sCurrentMode = MODE_IR_TO_TOUCH;
static bool sAlwaysTouch = false;
static bool sDsAspect4x3 = false;
static bool sDpadToRightStick = false;
static int32_t sIrSensitivity = 100;
static int32_t sSmoothing = 35;

static uint64_t sActiveTitleId = 0;
static bool sPluginPaused = true;
static bool sConfigMenuOpen = false;
static bool sNotificationsReady = false;
static bool sMplsRequested = false;
static void *sMplsWorkBuf = nullptr;
static uint8_t sLastExtensionType = WPAD_EXT_CORE;
static uint32_t sPrevHold = 0;
static uint32_t sPrevMappedBits = 0;
static float sLastTouchX = 2048.0f;
static float sLastTouchY = 2048.0f;

static KPADStatus sCachedKpad = {};
static bool sHasCachedKpad = false;

static inline float clampf(float val, float minVal, float maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

static bool IsMotionPlusExt(uint8_t extType) {
    return extType == WPAD_EXT_MPLUS || extType == WPAD_EXT_MPLUS_NUNCHUK;
}

static void EnsureMplsWorkarea() {
    if (sMplsWorkBuf != nullptr) {
        return;
    }
    uint32_t workSize = KPADGetMplsWorkSize();
    if (workSize > 0) {
        sMplsWorkBuf = MEMAllocFromDefaultHeapEx(workSize, 32);
        if (sMplsWorkBuf != nullptr) {
            KPADSetMplsWorkarea(sMplsWorkBuf);
        }
    }
}

static void FreeMplsWorkarea() {
    if (sMplsWorkBuf != nullptr) {
        KPADDisableMpls(WPAD_CHAN_0);
        KPADSetMplsWorkarea(nullptr);
        MEMFreeToDefaultHeap(sMplsWorkBuf);
        sMplsWorkBuf = nullptr;
    }
}

static void RequestMotionPlusEnable(uint8_t extType) {
    EnsureMplsWorkarea();
    bool hasNunchuk = (extType == WPAD_EXT_NUNCHUK || extType == WPAD_EXT_MPLUS_NUNCHUK);
    KPADMplsMode mode = hasNunchuk ? WPAD_MPLS_MODE_MPLS_NUNCHUK : WPAD_MPLS_MODE_MPLS_ONLY;
    KPADEnableMpls(WPAD_CHAN_0, mode);
    sMplsRequested = true;
}

static void ResetTouchFilterState() {
    sLastTouchX = 2048.0f;
    sLastTouchY = 2048.0f;
}

static const char *GetWiimoteInputName(int32_t inputId) {
    switch (inputId) {
        case INPUT_WIIMOTE_A:     return "Wiimote A";
        case INPUT_WIIMOTE_B:     return "Wiimote B";
        case INPUT_WIIMOTE_1:     return "Wiimote 1";
        case INPUT_WIIMOTE_2:     return "Wiimote 2";
        case INPUT_WIIMOTE_PLUS:  return "Wiimote +";
        case INPUT_WIIMOTE_MINUS: return "Wiimote -";
        case INPUT_WIIMOTE_UP:    return "Wiimote D-Pad Up";
        case INPUT_WIIMOTE_DOWN:  return "Wiimote D-Pad Down";
        case INPUT_WIIMOTE_LEFT:  return "Wiimote D-Pad Left";
        case INPUT_WIIMOTE_RIGHT: return "Wiimote D-Pad Right";
        case INPUT_NUNCHUK_Z:     return "Nunchuk Z";
        case INPUT_NUNCHUK_C:     return "Nunchuk C";
        case INPUT_NONE:
        default:                  return "None (Unmapped)";
    }
}

static bool IsWiimoteInputPressed(int32_t inputId, const KPADStatus &kpad) {
    uint32_t wHold = kpad.hold;
    bool hasNunchuk = (kpad.extensionType == WPAD_EXT_NUNCHUK || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK);
    uint32_t nHold = hasNunchuk ? kpad.nunchuk.hold : 0;

    switch (inputId) {
        case INPUT_WIIMOTE_A:     return (wHold & WPAD_BUTTON_A) != 0;
        case INPUT_WIIMOTE_B:     return (wHold & WPAD_BUTTON_B) != 0;
        case INPUT_WIIMOTE_1:     return (wHold & WPAD_BUTTON_1) != 0;
        case INPUT_WIIMOTE_2:     return (wHold & WPAD_BUTTON_2) != 0;
        case INPUT_WIIMOTE_PLUS:  return (wHold & WPAD_BUTTON_PLUS) != 0;
        case INPUT_WIIMOTE_MINUS: return (wHold & WPAD_BUTTON_MINUS) != 0;
        case INPUT_WIIMOTE_UP:    return (wHold & WPAD_BUTTON_UP) != 0;
        case INPUT_WIIMOTE_DOWN:  return (wHold & WPAD_BUTTON_DOWN) != 0;
        case INPUT_WIIMOTE_LEFT:  return (wHold & WPAD_BUTTON_LEFT) != 0;
        case INPUT_WIIMOTE_RIGHT: return (wHold & WPAD_BUTTON_RIGHT) != 0;
        case INPUT_NUNCHUK_Z:     return (nHold & WPAD_NUNCHUK_BUTTON_Z) != 0;
        case INPUT_NUNCHUK_C:     return (nHold & WPAD_NUNCHUK_BUTTON_C) != 0;
        case INPUT_NONE:
        default:                  return false;
    }
}

static int32_t DetectSingleWiimotePress(const KPADStatus &kpad) {
    uint32_t wHold = kpad.hold;
    bool hasNunchuk = (kpad.extensionType == WPAD_EXT_NUNCHUK || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK);
    uint32_t nHold = hasNunchuk ? kpad.nunchuk.hold : 0;

    int32_t detected = INPUT_NONE;
    int count = 0;

    auto record = [&](int32_t id) {
        detected = id;
        count++;
    };

    if (wHold & WPAD_BUTTON_A)     record(INPUT_WIIMOTE_A);
    if (wHold & WPAD_BUTTON_B)     record(INPUT_WIIMOTE_B);
    if (wHold & WPAD_BUTTON_1)     record(INPUT_WIIMOTE_1);
    if (wHold & WPAD_BUTTON_2)     record(INPUT_WIIMOTE_2);
    if (wHold & WPAD_BUTTON_PLUS)  record(INPUT_WIIMOTE_PLUS);
    if (wHold & WPAD_BUTTON_MINUS) record(INPUT_WIIMOTE_MINUS);
    if (wHold & WPAD_BUTTON_UP)    record(INPUT_WIIMOTE_UP);
    if (wHold & WPAD_BUTTON_DOWN)  record(INPUT_WIIMOTE_DOWN);
    if (wHold & WPAD_BUTTON_LEFT)  record(INPUT_WIIMOTE_LEFT);
    if (wHold & WPAD_BUTTON_RIGHT) record(INPUT_WIIMOTE_RIGHT);
    if (nHold & WPAD_NUNCHUK_BUTTON_Z) record(INPUT_NUNCHUK_Z);
    if (nHold & WPAD_NUNCHUK_BUTTON_C) record(INPUT_NUNCHUK_C);

    // Accept strictly a single button press; reject multi-button combinations
    return (count == 1) ? detected : INPUT_NONE;
}

static void MakeGameKey(char *outBuf, size_t outSize, uint64_t titleId, const char *baseKey) {
    std::snprintf(outBuf, outSize, "g_%016llx_%s", static_cast<unsigned long long>(titleId), baseKey);
}

template <typename T>
static void StoreActiveSetting(const char *baseKey, T value) {
    if (sActiveTitleId != 0) {
        char gameKey[64];
        MakeGameKey(gameKey, sizeof(gameKey), sActiveTitleId, baseKey);
        WUPSStorageAPI::Store(gameKey, value);
    } else {
        WUPSStorageAPI::Store(baseKey, value);
    }
}

static void LoadProfileForTitle(uint64_t titleId) {
    WUPSStorageAPI::GetOrStoreDefault("aimMode", sCurrentMode, static_cast<int32_t>(MODE_IR_TO_TOUCH));
    WUPSStorageAPI::GetOrStoreDefault("alwaysTouch", sAlwaysTouch, false);
    WUPSStorageAPI::GetOrStoreDefault("dsAspect4x3", sDsAspect4x3, false);
    WUPSStorageAPI::GetOrStoreDefault("dpadToRightStick", sDpadToRightStick, false);
    WUPSStorageAPI::GetOrStoreDefault("irSensitivity", sIrSensitivity, 100);
    WUPSStorageAPI::GetOrStoreDefault("smoothing", sSmoothing, 35);

    for (size_t i = 0; i < TARGET_COUNT; i++) {
        WUPSStorageAPI::GetOrStoreDefault(kTargetDefs[i].key, sButtonMappings[i], kTargetDefs[i].defaultInput);
    }

    if (titleId == 0) {
        return;
    }

    char keyBuf[64];
    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "aimMode");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sCurrentMode, sCurrentMode);

    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "alwaysTouch");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sAlwaysTouch, sAlwaysTouch);

    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "dsAspect4x3");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sDsAspect4x3, sDsAspect4x3);

    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "dpadToRightStick");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sDpadToRightStick, sDpadToRightStick);

    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "irSensitivity");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sIrSensitivity, sIrSensitivity);

    MakeGameKey(keyBuf, sizeof(keyBuf), titleId, "smoothing");
    WUPSStorageAPI::GetOrStoreDefault(keyBuf, sSmoothing, sSmoothing);

    for (size_t i = 0; i < TARGET_COUNT; i++) {
        MakeGameKey(keyBuf, sizeof(keyBuf), titleId, kTargetDefs[i].key);
        WUPSStorageAPI::GetOrStoreDefault(keyBuf, sButtonMappings[i], sButtonMappings[i]);
    }

    WUPSStorageAPI::SaveStorage();
}

static void ShowToast(const char *msg) {
    if (sNotificationsReady) {
        NotificationModule_AddInfoNotification(msg);
    }
}

static void MuteKpadInputs(KPADStatus *data, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        data[i].hold = 0;
        data[i].trigger = 0;
        data[i].release = 0;
        data[i].acc = {0.0f, 0.0f, 0.0f};
        data[i].pos = {0.0f, 0.0f};
        data[i].nunchuk.hold = 0;
        data[i].nunchuk.trigger = 0;
        data[i].nunchuk.release = 0;
        data[i].nunchuk.stick = {0.0f, 0.0f};
        data[i].mplus.acc = {0.0f, 0.0f, 0.0f};
        data[i].mplus.angles = {0.0f, 0.0f, 0.0f};
    }
}

static void ResetCurrentGameToGlobalDefaults() {
    // Load true global defaults (titleId == 0) first so per-game overrides are replaced rather than re-saved
    LoadProfileForTitle(0);

    if (sActiveTitleId != 0) {
        StoreActiveSetting("aimMode", sCurrentMode);
        StoreActiveSetting("alwaysTouch", sAlwaysTouch);
        StoreActiveSetting("dsAspect4x3", sDsAspect4x3);
        StoreActiveSetting("dpadToRightStick", sDpadToRightStick);
        StoreActiveSetting("irSensitivity", sIrSensitivity);
        StoreActiveSetting("smoothing", sSmoothing);

        for (size_t i = 0; i < TARGET_COUNT; i++) {
            StoreActiveSetting(kTargetDefs[i].key, sButtonMappings[i]);
        }
    }

    WUPSStorageAPI::SaveStorage();
    ShowToast(sActiveTitleId != 0
                  ? "WiimoteToVPAD: Reset game to global defaults"
                  : "WiimoteToVPAD: Reloaded global defaults");
}

class OwnedConfigItem : public WUPSConfigItem {
public:
    explicit OwnedConfigItem(WUPSConfigItemHandle handle) : WUPSConfigItem(handle) {}
};

class ConfigItemWiimoteBind : public WUPSConfigItem {
public:
    explicit ConfigItemWiimoteBind(WUPSConfigItemHandle handle, size_t targetIdx)
        : WUPSConfigItem(handle),
          mTargetIdx(targetIdx),
          mCapturing(false),
          mWaitRelease(false) {
        refreshDisplay();
    }

    static WUPSConfigAPICallbackStatus Create(size_t targetIdx, WUPSConfigItemHandle *outHandle) {
        if (outHandle == nullptr || targetIdx >= TARGET_COUNT) {
            return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
        }

        auto *self = new ConfigItemWiimoteBind(WUPSConfigItemHandle{}, targetIdx);

        WUPSConfigAPIItemCallbacksV2 callbacks{};
        callbacks.getCurrentValueDisplay = &ConfigItemWiimoteBind::GetCurrentValueDisplayCB;
        callbacks.getCurrentValueSelectedDisplay = &ConfigItemWiimoteBind::GetCurrentValueSelectedDisplayCB;
        callbacks.onSelected = &ConfigItemWiimoteBind::OnSelectedCB;
        callbacks.restoreDefault = &ConfigItemWiimoteBind::RestoreDefaultCB;
        callbacks.isMovementAllowed = &ConfigItemWiimoteBind::IsMovementAllowedCB;
        callbacks.onInput = &ConfigItemWiimoteBind::OnInputCB;
        callbacks.onInputEx = nullptr;
        callbacks.onDelete = &ConfigItemWiimoteBind::OnDeleteCB;

        WUPSConfigAPIItemOptionsV2 options{};
        options.displayName = kTargetDefs[targetIdx].label;
        options.context = self;
        options.callbacks = callbacks;

        WUPSConfigItemHandle handle{};
        WUPSConfigAPIStatus status = WUPSConfigAPI_Item_Create(options, &handle);
        if (status != WUPSCONFIG_API_RESULT_SUCCESS || handle.handle == nullptr) {
            delete self;
            return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
        }

        *outHandle = handle;
        return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
    }

    void refreshDisplay() {
        if (mCapturing) {
            mDisplayText = "[Press Wiimote/Nunchuk btn | X: Clear | B: Cancel]";
        } else {
            mDisplayText = GetWiimoteInputName(sButtonMappings[mTargetIdx]);
        }
    }

    int32_t getCurrentValueDisplay(char *out_buf, int32_t out_size) const {
        if (out_buf == nullptr || out_size <= 0) return 0;
        std::snprintf(out_buf, static_cast<size_t>(out_size), "%s", mDisplayText.c_str());
        return 0;
    }

    int32_t getCurrentValueSelectedDisplay(char *out_buf, int32_t out_size) const {
        if (out_buf == nullptr || out_size <= 0) return 0;
        if (mCapturing) {
            std::snprintf(out_buf, static_cast<size_t>(out_size), "%s", mDisplayText.c_str());
        } else {
            std::snprintf(out_buf, static_cast<size_t>(out_size), "< %s > (A: Bind | X: Clear)", mDisplayText.c_str());
        }
        return 0;
    }

    void onSelected(bool isSelected) {
        if (!isSelected) {
            mCapturing = false;
            mWaitRelease = false;
            refreshDisplay();
        }
    }

    void onInput(WUPSConfigSimplePadData input);

    bool isMovementAllowed() const {
        return !mCapturing;
    }

    void restoreDefault() {
        sButtonMappings[mTargetIdx] = kTargetDefs[mTargetIdx].defaultInput;
        StoreActiveSetting(kTargetDefs[mTargetIdx].key, sButtonMappings[mTargetIdx]);
        mCapturing = false;
        mWaitRelease = false;
        refreshDisplay();
    }

private:
    static ConfigItemWiimoteBind *FromContext(void *context) {
        return static_cast<ConfigItemWiimoteBind *>(context);
    }

    static int32_t GetCurrentValueDisplayCB(void *context, char *out_buf, int32_t out_size) {
        auto *self = FromContext(context);
        return self ? self->getCurrentValueDisplay(out_buf, out_size) : 0;
    }

    static int32_t GetCurrentValueSelectedDisplayCB(void *context, char *out_buf, int32_t out_size) {
        auto *self = FromContext(context);
        return self ? self->getCurrentValueSelectedDisplay(out_buf, out_size) : 0;
    }

    static void OnSelectedCB(void *context, bool isSelected) {
        if (auto *self = FromContext(context)) {
            self->onSelected(isSelected);
        }
    }

    static void RestoreDefaultCB(void *context) {
        if (auto *self = FromContext(context)) {
            self->restoreDefault();
        }
    }

    static bool IsMovementAllowedCB(void *context) {
        auto *self = FromContext(context);
        return self ? self->isMovementAllowed() : true;
    }

    static void OnInputCB(void *context, WUPSConfigSimplePadData input) {
        if (auto *self = FromContext(context)) {
            self->onInput(input);
        }
    }

    static void OnDeleteCB(void *context) {
        delete FromContext(context);
    }

    size_t mTargetIdx;
    bool mCapturing;
    bool mWaitRelease;
    std::string mDisplayText;
};

class ConfigItemResetGame : public WUPSConfigItem {
public:
    explicit ConfigItemResetGame(WUPSConfigItemHandle handle)
        : WUPSConfigItem(handle),
          mStatusText("Press A to reset"),
          mWaitReleaseA(false) {}

    static WUPSConfigAPICallbackStatus Create(WUPSConfigItemHandle *outHandle) {
        if (outHandle == nullptr) {
            return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
        }

        auto *self = new ConfigItemResetGame(WUPSConfigItemHandle{});

        WUPSConfigAPIItemCallbacksV2 callbacks{};
        callbacks.getCurrentValueDisplay = &ConfigItemResetGame::GetCurrentValueDisplayCB;
        callbacks.getCurrentValueSelectedDisplay = &ConfigItemResetGame::GetCurrentValueSelectedDisplayCB;
        callbacks.onSelected = &ConfigItemResetGame::OnSelectedCB;
        callbacks.restoreDefault = nullptr;
        callbacks.isMovementAllowed = nullptr;
        callbacks.onInput = &ConfigItemResetGame::OnInputCB;
        callbacks.onInputEx = nullptr;
        callbacks.onDelete = &ConfigItemResetGame::OnDeleteCB;

        WUPSConfigAPIItemOptionsV2 options{};
        options.displayName = "Reset Game to Global Defaults";
        options.context = self;
        options.callbacks = callbacks;

        WUPSConfigItemHandle handle{};
        WUPSConfigAPIStatus status = WUPSConfigAPI_Item_Create(options, &handle);
        if (status != WUPSCONFIG_API_RESULT_SUCCESS || handle.handle == nullptr) {
            delete self;
            return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
        }

        *outHandle = handle;
        return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
    }

    int32_t getCurrentValueDisplay(char *out_buf, int32_t out_size) const {
        if (out_buf == nullptr || out_size <= 0) return 0;
        std::snprintf(out_buf, static_cast<size_t>(out_size), "%s", mStatusText.c_str());
        return 0;
    }

    int32_t getCurrentValueSelectedDisplay(char *out_buf, int32_t out_size) const {
        if (out_buf == nullptr || out_size <= 0) return 0;
        std::snprintf(out_buf, static_cast<size_t>(out_size), "< %s >", mStatusText.c_str());
        return 0;
    }

    void onSelected(bool isSelected) {
        if (!isSelected) {
            mWaitReleaseA = false;
        }
    }

    void onInput(WUPSConfigSimplePadData input) {
        bool aHeld = (input.buttons_d & WUPS_CONFIG_BUTTON_A) != 0;
        if (!aHeld) {
            mWaitReleaseA = false;
            return;
        }
        if (!mWaitReleaseA) {
            mWaitReleaseA = true;
            ResetCurrentGameToGlobalDefaults();
            mStatusText = "Reset applied";
        }
    }

private:
    static int32_t GetCurrentValueDisplayCB(void *context, char *out_buf, int32_t out_size) {
        auto *self = static_cast<ConfigItemResetGame *>(context);
        return self ? self->getCurrentValueDisplay(out_buf, out_size) : 0;
    }

    static int32_t GetCurrentValueSelectedDisplayCB(void *context, char *out_buf, int32_t out_size) {
        auto *self = static_cast<ConfigItemResetGame *>(context);
        return self ? self->getCurrentValueSelectedDisplay(out_buf, out_size) : 0;
    }

    static void OnSelectedCB(void *context, bool isSelected) {
        if (auto *self = static_cast<ConfigItemResetGame *>(context)) {
            self->onSelected(isSelected);
        }
    }

    static void OnInputCB(void *context, WUPSConfigSimplePadData input) {
        if (auto *self = static_cast<ConfigItemResetGame *>(context)) {
            self->onInput(input);
        }
    }

    static void OnDeleteCB(void *context) {
        delete static_cast<ConfigItemResetGame *>(context);
    }

    std::string mStatusText;
    bool mWaitReleaseA;
};

static void OnAimModeChanged([[maybe_unused]] ConfigItemMultipleValues *item, uint32_t newValue) {
    sCurrentMode = static_cast<int32_t>(newValue);
    StoreActiveSetting("aimMode", sCurrentMode);
}

static void OnAlwaysTouchChanged([[maybe_unused]] ConfigItemBoolean *item, bool newValue) {
    sAlwaysTouch = newValue;
    StoreActiveSetting("alwaysTouch", sAlwaysTouch);
}

static void OnDsAspectChanged([[maybe_unused]] ConfigItemBoolean *item, bool newValue) {
    sDsAspect4x3 = newValue;
    StoreActiveSetting("dsAspect4x3", sDsAspect4x3);
}

static void OnDpadToRightStickChanged([[maybe_unused]] ConfigItemBoolean *item, bool newValue) {
    sDpadToRightStick = newValue;
    StoreActiveSetting("dpadToRightStick", sDpadToRightStick);
}

static void OnSensitivityChanged([[maybe_unused]] ConfigItemIntegerRange *item, int32_t newValue) {
    sIrSensitivity = newValue;
    StoreActiveSetting("irSensitivity", sIrSensitivity);
}

static void OnSmoothingChanged([[maybe_unused]] ConfigItemIntegerRange *item, int32_t newValue) {
    sSmoothing = newValue;
    StoreActiveSetting("smoothing", sSmoothing);
}

static WUPSConfigAPICallbackStatus ConfigMenuOpenedCallback(WUPSConfigCategoryHandle rootHandle) {
    sConfigMenuOpen = true;
    WUPSConfigCategory root = WUPSConfigCategory(rootHandle);

    static constexpr WUPSConfigItemMultipleValues::ValuePair aimModes[] = {
        {MODE_IR_TO_TOUCH, "IR-to-Touch (Kid Icarus / DS)"},
        {MODE_IR_TO_GYRO,  "Gyro / IR (Star Fox Zero)"}
    };

    auto aimModeItem = WUPSConfigItemMultipleValues::CreateFromValue(
        "aimMode", "Aiming Mode",
        static_cast<int32_t>(MODE_IR_TO_TOUCH), sCurrentMode,
        std::span<const WUPSConfigItemMultipleValues::ValuePair>(aimModes, 2),
        &OnAimModeChanged);
    if (aimModeItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(aimModeItem));

    auto alwaysTouchItem = WUPSConfigItemBoolean::Create(
        "alwaysTouch", "Always-Touch (No Hold B)", false, sAlwaysTouch, &OnAlwaysTouchChanged);
    if (alwaysTouchItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(alwaysTouchItem));

    auto dsAspectItem = WUPSConfigItemBoolean::Create(
        "dsAspect4x3", "4:3 DS Screen Bounds", false, sDsAspect4x3, &OnDsAspectChanged);
    if (dsAspectItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(dsAspectItem));

    auto dpadRightStickItem = WUPSConfigItemBoolean::Create(
        "dpadToRightStick", "D-Pad to Right Stick", false, sDpadToRightStick, &OnDpadToRightStickChanged);
    if (dpadRightStickItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(dpadRightStickItem));

    auto sensitivityItem = WUPSConfigItemIntegerRange::Create(
        "irSensitivity", "IR / Gyro Sensitivity (%)", 100, sIrSensitivity, 50, 200, &OnSensitivityChanged);
    if (sensitivityItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(sensitivityItem));

    auto smoothingItem = WUPSConfigItemIntegerRange::Create(
        "smoothing", "Pointer Smoothing (%)", 35, sSmoothing, 0, 85, &OnSmoothingChanged);
    if (smoothingItem.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(std::move(smoothingItem));

    WUPSConfigCategory buttonsCat = WUPSConfigCategory::Create("Button Mapping");
    if (buttonsCat.getHandle().handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }

    for (size_t i = 0; i < TARGET_COUNT; i++) {
        WUPSConfigItemHandle bindHandle{};
        if (ConfigItemWiimoteBind::Create(i, &bindHandle) != WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS) {
            return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
        }
        buttonsCat.add(OwnedConfigItem(bindHandle));
    }

    root.add(std::move(buttonsCat));

    WUPSConfigItemHandle resetHandle{};
    if (ConfigItemResetGame::Create(&resetHandle) != WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS || resetHandle.handle == nullptr) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    root.add(OwnedConfigItem(resetHandle));

    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

static void ConfigMenuClosedCallback() {
    sConfigMenuOpen = false;
    WUPSStorageAPI::SaveStorage();
}

INITIALIZE_PLUGIN() {
    if (NotificationModule_InitLibrary() == NOTIFICATION_MODULE_RESULT_SUCCESS) {
        sNotificationsReady = true;
    }

    WUPSConfigAPIOptionsV1 configOptions = {.name = "WiimoteToVPAD"};
    WUPSConfigAPI_Init(configOptions, ConfigMenuOpenedCallback, ConfigMenuClosedCallback);

    sActiveTitleId = 0;
    LoadProfileForTitle(0);
    WUPSStorageAPI::SaveStorage();
}

DEINITIALIZE_PLUGIN() {
    FreeMplsWorkarea();
    if (sNotificationsReady) {
        NotificationModule_DeInitLibrary();
        sNotificationsReady = false;
    }
}

ON_APPLICATION_START() {
    KPADInit();
    WPADEnableURCC(1);
    EnsureMplsWorkarea();
    sMplsRequested = false;
    sLastExtensionType = WPAD_EXT_CORE;
    sHasCachedKpad = false;
    sPluginPaused = true;
    sPrevHold = 0;
    sPrevMappedBits = 0;
    ResetTouchFilterState();

    sActiveTitleId = OSGetTitleID();
    LoadProfileForTitle(sActiveTitleId);
}

ON_APPLICATION_ENDS() {
    WUPSStorageAPI::SaveStorage();
    FreeMplsWorkarea();
    sActiveTitleId = 0;
    sPluginPaused = true;
    sConfigMenuOpen = false;
    sMplsRequested = false;
    sLastExtensionType = WPAD_EXT_CORE;
    sHasCachedKpad = false;
    sPrevHold = 0;
    sPrevMappedBits = 0;
    ResetTouchFilterState();
}

DECL_FUNCTION(int32_t, KPADReadEx, KPADChan chan, KPADStatus *data, uint32_t size, KPADError *error) {
    int32_t res = real_KPADReadEx(chan, data, size, error);
    if (chan == WPAD_CHAN_0 && res > 0 && data != nullptr) {
        sCachedKpad = data[0];
        sHasCachedKpad = true;
        if (!sPluginPaused && !sConfigMenuOpen) MuteKpadInputs(data, res);
    }
    return res;
}

DECL_FUNCTION(int32_t, KPADRead, KPADChan chan, KPADStatus *data, uint32_t size) {
    int32_t res = real_KPADRead(chan, data, size);
    if (chan == WPAD_CHAN_0 && res > 0 && data != nullptr) {
        sCachedKpad = data[0];
        sHasCachedKpad = true;
        if (!sPluginPaused && !sConfigMenuOpen) MuteKpadInputs(data, res);
    }
    return res;
}

void ConfigItemWiimoteBind::onInput(WUPSConfigSimplePadData input) {
    if (!mCapturing) {
        if (input.buttons_d & WUPS_CONFIG_BUTTON_A) {
            mCapturing = true;
            mWaitRelease = true;
            refreshDisplay();
        } else if (input.buttons_d & WUPS_CONFIG_BUTTON_X) {
            sButtonMappings[mTargetIdx] = INPUT_NONE;
            StoreActiveSetting(kTargetDefs[mTargetIdx].key, sButtonMappings[mTargetIdx]);
            refreshDisplay();
        }
        return;
    }

    if (input.buttons_d & WUPS_CONFIG_BUTTON_B) {
        mCapturing = false;
        mWaitRelease = false;
        refreshDisplay();
        return;
    }

    if (input.buttons_d & WUPS_CONFIG_BUTTON_X) {
        sButtonMappings[mTargetIdx] = INPUT_NONE;
        StoreActiveSetting(kTargetDefs[mTargetIdx].key, sButtonMappings[mTargetIdx]);
        mCapturing = false;
        mWaitRelease = false;
        refreshDisplay();
        return;
    }

    KPADStatus kpad = {};
    KPADError kpadErr = KPAD_ERROR_OK;
    int32_t readCount = real_KPADReadEx(WPAD_CHAN_0, &kpad, 1, &kpadErr);
    if (readCount <= 0 || kpadErr != KPAD_ERROR_OK) {
        if (sHasCachedKpad) {
            kpad = sCachedKpad;
        } else {
            return;
        }
    }

    bool anyHeld = (kpad.hold != 0) ||
                   ((kpad.extensionType == WPAD_EXT_NUNCHUK || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK) && kpad.nunchuk.hold != 0);

    if (mWaitRelease) {
        if (!anyHeld) {
            mWaitRelease = false;
        }
        return;
    }

    int32_t pressed = DetectSingleWiimotePress(kpad);
    if (pressed != INPUT_NONE) {
        sButtonMappings[mTargetIdx] = pressed;
        StoreActiveSetting(kTargetDefs[mTargetIdx].key, sButtonMappings[mTargetIdx]);
        mCapturing = false;
        mWaitRelease = false;
        refreshDisplay();
    }
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *outError) {
    int32_t result = real_VPADRead(chan, buffers, count, outError);
    if (chan != VPAD_CHAN_0 || count == 0 || buffers == nullptr) return result;

    KPADStatus kpad = {};
    KPADError kpadErr = KPAD_ERROR_OK;
    int32_t readCount = real_KPADReadEx(WPAD_CHAN_0, &kpad, 1, &kpadErr);

    if (kpadErr == KPAD_ERROR_UNINITIALIZED) {
        KPADInit();
        WPADEnableURCC(1);
        EnsureMplsWorkarea();
        return result;
    }
    if (kpadErr == static_cast<KPADError>(WPAD_ERROR_NO_CONTROLLER)) {
        sMplsRequested = false;
        sLastExtensionType = WPAD_EXT_CORE;
        sHasCachedKpad = false;
        sPrevMappedBits = 0;
        ResetTouchFilterState();
        return result;
    }

    bool freshKpadRead = (readCount > 0 && kpadErr == KPAD_ERROR_OK);
    if (freshKpadRead) {
        sLastExtensionType = kpad.extensionType;
        sCachedKpad = kpad;
        sHasCachedKpad = true;
    } else if (sHasCachedKpad) {
        kpad = sCachedKpad;
        readCount = 1;
    } else {
        return result;
    }

    if (!sMplsRequested) {
        RequestMotionPlusEnable(kpad.extensionType);
    }

    uint32_t wHold = kpad.hold;
    uint32_t wTrig = wHold & ~sPrevHold;
    sPrevHold = wHold;

    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_UP)) {
        sPluginPaused = !sPluginPaused;
        sPrevMappedBits = 0;
        sMplsRequested = false;
        if (!sPluginPaused) {
            ResetTouchFilterState();
        }
        ShowToast(sPluginPaused ? "WiimoteToVPAD: PAUSED (Native Wiimote)" : "WiimoteToVPAD: ACTIVE (GamePad Mode)");
        return result;
    }
    if (sPluginPaused || sConfigMenuOpen) {
        sPrevMappedBits = 0;
        return result;
    }

    if (result <= 0) {
        return result;
    }

    VPADStatus &vpad = buffers[0];

    // Suppress Wiimote 2 and the triggered D-Pad direction on the frame a 2 + D-Pad hotkey fires
    uint32_t suppressedButtons = 0;

    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_RIGHT)) {
        sCurrentMode = (sCurrentMode == MODE_IR_TO_TOUCH) ? MODE_IR_TO_GYRO : MODE_IR_TO_TOUCH;
        ShowToast(sCurrentMode == MODE_IR_TO_GYRO ? "WiimoteToVPAD: Gyro / IR Mode" : "WiimoteToVPAD: IR-to-Touch Mode");
        StoreActiveSetting("aimMode", sCurrentMode);
        suppressedButtons |= (WPAD_BUTTON_2 | WPAD_BUTTON_RIGHT);
    }
    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_DOWN)) {
        sAlwaysTouch = !sAlwaysTouch;
        ShowToast(sAlwaysTouch ? "WiimoteToVPAD: Always-Touch ON" : "WiimoteToVPAD: Hold B to Touch");
        StoreActiveSetting("alwaysTouch", sAlwaysTouch);
        suppressedButtons |= (WPAD_BUTTON_2 | WPAD_BUTTON_DOWN);
    }
    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_LEFT)) {
        sDsAspect4x3 = !sDsAspect4x3;
        ShowToast(sDsAspect4x3 ? "WiimoteToVPAD: 4:3 DS Touch Bounds" : "WiimoteToVPAD: 16:9 Fullscreen Touch");
        StoreActiveSetting("dsAspect4x3", sDsAspect4x3);
        suppressedButtons |= (WPAD_BUTTON_2 | WPAD_BUTTON_LEFT);
    }

    uint32_t effectiveHold = wHold & ~suppressedButtons;
    KPADStatus effectiveKpad = kpad;
    effectiveKpad.hold = effectiveHold;

    uint32_t mappedButtons = 0;

    // Evaluate all 12 configurable GamePad targets (one physical button can trigger multiple targets)
    for (size_t i = 0; i < TARGET_COUNT; i++) {
        if (IsWiimoteInputPressed(sButtonMappings[i], effectiveKpad)) {
            mappedButtons |= kTargetDefs[i].vpadMask;
        }
    }

    // Fixed system button & optional D-Pad mapping
    if (effectiveHold & WPAD_BUTTON_HOME) mappedButtons |= VPAD_BUTTON_HOME;

    if (sDpadToRightStick) {
        float rx = 0.0f;
        float ry = 0.0f;
        if (effectiveHold & WPAD_BUTTON_LEFT)  rx -= 1.0f;
        if (effectiveHold & WPAD_BUTTON_RIGHT) rx += 1.0f;
        if (effectiveHold & WPAD_BUTTON_DOWN)  ry -= 1.0f;
        if (effectiveHold & WPAD_BUTTON_UP)    ry += 1.0f;
        if (rx != 0.0f || ry != 0.0f) {
            vpad.rightStick.x = rx;
            vpad.rightStick.y = ry;
        }
    } else {
        if (effectiveHold & WPAD_BUTTON_UP)    mappedButtons |= VPAD_BUTTON_UP;
        if (effectiveHold & WPAD_BUTTON_DOWN)  mappedButtons |= VPAD_BUTTON_DOWN;
        if (effectiveHold & WPAD_BUTTON_LEFT)  mappedButtons |= VPAD_BUTTON_LEFT;
        if (effectiveHold & WPAD_BUTTON_RIGHT) mappedButtons |= VPAD_BUTTON_RIGHT;
    }

    if (kpad.extensionType == WPAD_EXT_NUNCHUK || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK) {
        float nx = clampf(kpad.nunchuk.stick.x, -1.0f, 1.0f);
        float ny = clampf(kpad.nunchuk.stick.y, -1.0f, 1.0f);
        if (std::fabs(nx) > 0.08f || std::fabs(ny) > 0.08f) {
            vpad.leftStick.x = nx;
            vpad.leftStick.y = ny;
        }
    }

    // Compute per-call edge transitions against the mapped buttons present on the prior VPADRead call
    uint32_t rawHold = vpad.hold;
    uint32_t rawTrig = vpad.trigger;
    uint32_t rawRel  = vpad.release;

    uint32_t basePrevHold = (rawHold & ~sPrevMappedBits);
    uint32_t nextHold = basePrevHold | mappedButtons;

    // Newly pressed mapped bits trigger once on rising edge; previously held mapped bits now sit in hold
    uint32_t mappedTrig = mappedButtons & ~sPrevMappedBits;
    uint32_t mappedRel  = sPrevMappedBits & ~mappedButtons;

    vpad.hold = nextHold;
    vpad.trigger = (rawTrig & ~sPrevMappedBits) | mappedTrig;
    vpad.release = (rawRel & ~sPrevMappedBits) | mappedRel;
    sPrevMappedBits = mappedButtons;

    // Populate GamePad accelerometer fields in all active modes so drc-test and games
    // receive live gravity and linear acceleration vectors from the Wiimote.
    vpad.accelorometer.acc.x = kpad.acc.x;
    vpad.accelorometer.acc.y = -kpad.acc.z;
    vpad.accelorometer.acc.z = -kpad.acc.y;
    vpad.accelorometer.magnitude = kpad.accMagnitude;
    vpad.accelorometer.variation = kpad.accVariation;

    bool irValid = (kpad.posValid > 0);
    float sens = static_cast<float>(sIrSensitivity) / 100.0f;

    // Clamped values for touch screen bounds [0, 4095]
    float irX = clampf(kpad.pos.x * sens, -1.0f, 1.0f);
    float irY = clampf(kpad.pos.y * sens, -1.0f, 1.0f);

    if (sCurrentMode == MODE_IR_TO_TOUCH) {
        if (irValid) {
            float scaleX = sDsAspect4x3 ? 1536.0f : 2048.0f;
            float targetX = 2048.0f + (irX * scaleX);
            float targetY = 2048.0f - (irY * 2048.0f);
            float smoothFactor = clampf(static_cast<float>(sSmoothing) / 100.0f, 0.0f, 0.85f);
            sLastTouchX = sLastTouchX * smoothFactor + targetX * (1.0f - smoothFactor);
            sLastTouchY = sLastTouchY * smoothFactor + targetY * (1.0f - smoothFactor);
        }
        bool shouldTouch = sAlwaysTouch || ((effectiveHold & WPAD_BUTTON_B) != 0);
        if (shouldTouch && irValid) {
            vpad.tpNormal.touched = 1;
            vpad.tpNormal.x = static_cast<uint16_t>(clampf(sLastTouchX, 0.0f, 4095.0f));
            vpad.tpNormal.y = static_cast<uint16_t>(clampf(sLastTouchY, 0.0f, 4095.0f));
            vpad.tpNormal.validity = VPAD_VALID;
            vpad.tpFiltered1 = vpad.tpNormal;
            vpad.tpFiltered2 = vpad.tpNormal;
        } else {
            vpad.tpNormal.touched = 0;
            vpad.tpNormal.validity = 0;
            vpad.tpFiltered1 = vpad.tpNormal;
            vpad.tpFiltered2 = vpad.tpNormal;
        }
    } else if (sCurrentMode == MODE_IR_TO_GYRO) {
        bool hasMotionPlus = IsMotionPlusExt(kpad.extensionType);
        int mplsStatus = static_cast<int>(KPADGetMplsStatus(WPAD_CHAN_0));

        if (hasMotionPlus) {
            if (freshKpadRead && (mplsStatus == WPAD_MPLS_MODE_MPLS_ONLY || mplsStatus == WPAD_MPLS_MODE_MPLS_NUNCHUK)) {
                vpad.gyro.x = kpad.mplus.acc.x;
                vpad.gyro.y = kpad.mplus.acc.z;
                vpad.gyro.z = -kpad.mplus.acc.y;

                vpad.angle.x = kpad.mplus.angles.x;
                vpad.angle.y = kpad.mplus.angles.z;
                vpad.angle.z = -kpad.mplus.angles.y;

                vpad.direction.x = {kpad.mplus.dirX.x, kpad.mplus.dirX.y, kpad.mplus.dirX.z};
                vpad.direction.y = {kpad.mplus.dirY.x, kpad.mplus.dirY.y, kpad.mplus.dirY.z};
                vpad.direction.z = {kpad.mplus.dirZ.x, kpad.mplus.dirZ.y, kpad.mplus.dirZ.z};
            }
        } else {
            static float sSmoothGyroIrX = 0.0f;
            static float sSmoothGyroIrY = 0.0f;

            constexpr float kDeadzone = 0.05f;
            constexpr float kMaxScaledIr = 1.5f;
            float smoothFactor = clampf(static_cast<float>(sSmoothing) / 100.0f, 0.0f, 0.85f);

            float targetIrX = 0.0f;
            float targetIrY = 0.0f;
            if (irValid) {
                float rawX = kpad.pos.x * sens;
                float rawY = kpad.pos.y * sens;
                if (std::fabs(rawX) > kDeadzone) {
                    targetIrX = clampf(rawX, -kMaxScaledIr, kMaxScaledIr);
                }
                if (std::fabs(rawY) > kDeadzone) {
                    targetIrY = clampf(rawY, -kMaxScaledIr, kMaxScaledIr);
                }
            }

            sSmoothGyroIrX = sSmoothGyroIrX * smoothFactor + targetIrX * (1.0f - smoothFactor);
            sSmoothGyroIrY = sSmoothGyroIrY * smoothFactor + targetIrY * (1.0f - smoothFactor);

            float rollAngle = irValid
                ? std::atan2(-kpad.angle.x, -kpad.angle.y)
                : clampf(-kpad.acc.x, -1.0f, 1.0f) * 1.57f;
            vpad.gyro.z = rollAngle * 1.5f * sens;
            vpad.angle.z = rollAngle * 0.35f * sens;

            vpad.gyro.x = -sSmoothGyroIrY * 1.5f;
            vpad.gyro.y = -sSmoothGyroIrX * 1.5f;
            vpad.angle.x = -sSmoothGyroIrY * 0.35f;
            vpad.angle.y = -sSmoothGyroIrX * 0.35f;
        }
    }
    return result;
}
WUPS_MUST_REPLACE(KPADReadEx, WUPS_LOADER_LIBRARY_PADSCORE, KPADReadEx);
WUPS_MUST_REPLACE(KPADRead, WUPS_LOADER_LIBRARY_PADSCORE, KPADRead);
WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
