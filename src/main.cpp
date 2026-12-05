#include <wups.h>
#include <wups/config.h>
#include <wups/storage.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config/WUPSConfigItemIntegerRange.h>
#include <wups/config/WUPSConfigItemMultipleValues.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <notifications/notifications.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <span>

WUPS_PLUGIN_NAME("WiimoteToVPAD");
WUPS_PLUGIN_DESCRIPTION("Maps synced Wii Remote + Nunchuk IR, 360 stick, MotionPlus gyro, and buttons to Wii U GamePad");
WUPS_PLUGIN_VERSION("v1.9.2");
WUPS_PLUGIN_AUTHOR("Custom");
WUPS_PLUGIN_LICENSE("GPL");

WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("WiimoteToVPAD");

enum AimMode {
    MODE_IR_TO_TOUCH = 0,
    MODE_IR_TO_GYRO  = 1
};

static int32_t sCurrentMode = MODE_IR_TO_TOUCH;
static bool sAlwaysTouch = false;
static bool sDsAspect4x3 = false;
static int32_t sIrSensitivity = 100;
static int32_t sSmoothing = 35;

static uint64_t sActiveTitleId = 0;
static bool sPluginPaused = true;
static bool sNotificationsReady = false;
static bool sMplsRequested = false;
static uint32_t sPrevHold = 0;
static OSTime sLastHotkeyTime = 0;
static float sLastTouchX = 2048.0f;
static float sLastTouchY = 2048.0f;

static KPADStatus sCachedKpad = {};
static bool sHasCachedKpad = false;

static inline float clampf(float val, float minVal, float maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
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
    WUPSStorageAPI::GetOrStoreDefault("irSensitivity", sIrSensitivity, 100);
    WUPSStorageAPI::GetOrStoreDefault("smoothing", sSmoothing, 35);

    if (titleId == 0) {
        return;
    }

    char keyAimMode[64];
    char keyAlwaysTouch[64];
    char keyDsAspect[64];
    char keySensitivity[64];
    char keySmoothing[64];

    MakeGameKey(keyAimMode, sizeof(keyAimMode), titleId, "aimMode");
    MakeGameKey(keyAlwaysTouch, sizeof(keyAlwaysTouch), titleId, "alwaysTouch");
    MakeGameKey(keyDsAspect, sizeof(keyDsAspect), titleId, "dsAspect4x3");
    MakeGameKey(keySensitivity, sizeof(keySensitivity), titleId, "irSensitivity");
    MakeGameKey(keySmoothing, sizeof(keySmoothing), titleId, "smoothing");

    WUPSStorageAPI::GetOrStoreDefault(keyAimMode, sCurrentMode, sCurrentMode);
    WUPSStorageAPI::GetOrStoreDefault(keyAlwaysTouch, sAlwaysTouch, sAlwaysTouch);
    WUPSStorageAPI::GetOrStoreDefault(keyDsAspect, sDsAspect4x3, sDsAspect4x3);
    WUPSStorageAPI::GetOrStoreDefault(keySensitivity, sIrSensitivity, sIrSensitivity);
    WUPSStorageAPI::GetOrStoreDefault(keySmoothing, sSmoothing, sSmoothing);
    WUPSStorageAPI::SaveStorage();
}

static bool CheckHotkeyCooldown() {
    OSTime now = OSGetSystemTime();
    if (OSTicksToMilliseconds(now - sLastHotkeyTime) < 300) {
        return false;
    }
    sLastHotkeyTime = now;
    return true;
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

static void OnSensitivityChanged([[maybe_unused]] ConfigItemIntegerRange *item, int32_t newValue) {
    sIrSensitivity = newValue;
    StoreActiveSetting("irSensitivity", sIrSensitivity);
}

static void OnSmoothingChanged([[maybe_unused]] ConfigItemIntegerRange *item, int32_t newValue) {
    sSmoothing = newValue;
    StoreActiveSetting("smoothing", sSmoothing);
}

static WUPSConfigAPICallbackStatus ConfigMenuOpenedCallback(WUPSConfigCategoryHandle rootHandle) {
    WUPSConfigCategory root = WUPSConfigCategory(rootHandle);

    static constexpr WUPSConfigItemMultipleValues::ValuePair aimModes[] = {
        {MODE_IR_TO_TOUCH, "IR-to-Touch (Kid Icarus / DS)"},
        {MODE_IR_TO_GYRO,  "Gyro / IR (Star Fox Zero)"}
    };

    root.add(WUPSConfigItemMultipleValues::CreateFromValue(
        "aimMode", "Aiming Mode",
        static_cast<int32_t>(MODE_IR_TO_TOUCH), sCurrentMode,
        std::span<const WUPSConfigItemMultipleValues::ValuePair>(aimModes, 2),
        &OnAimModeChanged));

    root.add(WUPSConfigItemBoolean::Create("alwaysTouch", "Always-Touch (No Hold B)", false, sAlwaysTouch, &OnAlwaysTouchChanged));
    root.add(WUPSConfigItemBoolean::Create("dsAspect4x3", "4:3 DS Screen Bounds", false, sDsAspect4x3, &OnDsAspectChanged));
    root.add(WUPSConfigItemIntegerRange::Create("irSensitivity", "IR / Gyro Sensitivity (%)", 100, sIrSensitivity, 50, 200, &OnSensitivityChanged));
    root.add(WUPSConfigItemIntegerRange::Create("smoothing", "Pointer Smoothing (%)", 35, sSmoothing, 0, 85, &OnSmoothingChanged));

    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

static void ConfigMenuClosedCallback() {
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
    if (sNotificationsReady) {
        NotificationModule_DeInitLibrary();
        sNotificationsReady = false;
    }
}

ON_APPLICATION_START() {
    KPADInit();
    WPADEnableURCC(1);
    sMplsRequested = false;
    sHasCachedKpad = false;
    sPluginPaused = true;
    sPrevHold = 0;

    sActiveTitleId = OSGetTitleID();
    LoadProfileForTitle(sActiveTitleId);
}

ON_APPLICATION_ENDS() {
    WUPSStorageAPI::SaveStorage();
    sActiveTitleId = 0;
    sPluginPaused = true;
    sMplsRequested = false;
    sHasCachedKpad = false;
    sPrevHold = 0;
}

DECL_FUNCTION(int32_t, KPADReadEx, KPADChan chan, KPADStatus *data, uint32_t size, KPADError *error) {
    int32_t res = real_KPADReadEx(chan, data, size, error);
    if (chan == WPAD_CHAN_0 && res > 0 && data != nullptr) {
        sCachedKpad = data[0];
        sHasCachedKpad = true;
        if (!sPluginPaused) MuteKpadInputs(data, res);
    }
    return res;
}

DECL_FUNCTION(int32_t, KPADRead, KPADChan chan, KPADStatus *data, uint32_t size) {
    int32_t res = real_KPADRead(chan, data, size);
    if (chan == WPAD_CHAN_0 && res > 0 && data != nullptr) {
        sCachedKpad = data[0];
        sHasCachedKpad = true;
        if (!sPluginPaused) MuteKpadInputs(data, res);
    }
    return res;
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
        return result;
    }
    if (kpadErr == static_cast<KPADError>(WPAD_ERROR_NO_CONTROLLER)) {
        sMplsRequested = false;
        sHasCachedKpad = false;
        return result;
    }

    if (readCount > 0 && kpadErr == KPAD_ERROR_OK) {
        sCachedKpad = kpad;
        sHasCachedKpad = true;
    } else if (sHasCachedKpad) {
        kpad = sCachedKpad;
        readCount = 1;
    } else {
        return result;
    }

    if (!sMplsRequested) {
        KPADEnableMpls(WPAD_CHAN_0, static_cast<KPADMplsMode>(1));
        sMplsRequested = true;
    }

    uint32_t wHold = kpad.hold;
    uint32_t wTrig = wHold & ~sPrevHold;
    sPrevHold = wHold;

    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_UP) && CheckHotkeyCooldown()) {
        sPluginPaused = !sPluginPaused;
        ShowToast(sPluginPaused ? "WiimoteToVPAD: PAUSED (Native Wiimote)" : "WiimoteToVPAD: ACTIVE (GamePad Mode)");
        return result;
    }
    if (sPluginPaused) return result;

    if (result <= 0) {
        std::memset(&buffers[0], 0, sizeof(VPADStatus));
        result = 1;
        if (outError) *outError = VPAD_READ_SUCCESS;
    }

    VPADStatus &vpad = buffers[0];

    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_RIGHT) && CheckHotkeyCooldown()) {
        sCurrentMode = (sCurrentMode == MODE_IR_TO_TOUCH) ? MODE_IR_TO_GYRO : MODE_IR_TO_TOUCH;
        ShowToast(sCurrentMode == MODE_IR_TO_GYRO ? "WiimoteToVPAD: Gyro / IR Mode" : "WiimoteToVPAD: IR-to-Touch Mode");
        StoreActiveSetting("aimMode", sCurrentMode);
    }
    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_DOWN) && CheckHotkeyCooldown()) {
        sAlwaysTouch = !sAlwaysTouch;
        ShowToast(sAlwaysTouch ? "WiimoteToVPAD: Always-Touch ON" : "WiimoteToVPAD: Hold B to Touch");
        StoreActiveSetting("alwaysTouch", sAlwaysTouch);
    }
    if ((wHold & WPAD_BUTTON_2) && (wTrig & WPAD_BUTTON_LEFT) && CheckHotkeyCooldown()) {
        sDsAspect4x3 = !sDsAspect4x3;
        ShowToast(sDsAspect4x3 ? "WiimoteToVPAD: 4:3 DS Touch Bounds" : "WiimoteToVPAD: 16:9 Fullscreen Touch");
        StoreActiveSetting("dsAspect4x3", sDsAspect4x3);
    }

    uint32_t mappedButtons = 0;
    if (wHold & WPAD_BUTTON_A)     mappedButtons |= VPAD_BUTTON_A;
    if (wHold & WPAD_BUTTON_B)     mappedButtons |= VPAD_BUTTON_ZR;
    if (wHold & WPAD_BUTTON_1)     mappedButtons |= VPAD_BUTTON_PLUS;
    if (wHold & WPAD_BUTTON_2)     mappedButtons |= VPAD_BUTTON_MINUS;
    if (wHold & WPAD_BUTTON_PLUS)  mappedButtons |= VPAD_BUTTON_B;
    if (wHold & WPAD_BUTTON_MINUS) mappedButtons |= VPAD_BUTTON_Y;
    if (wHold & WPAD_BUTTON_HOME)  mappedButtons |= VPAD_BUTTON_HOME;
    if (wHold & WPAD_BUTTON_UP)    mappedButtons |= VPAD_BUTTON_UP;
    if (wHold & WPAD_BUTTON_DOWN)  mappedButtons |= VPAD_BUTTON_DOWN;
    if (wHold & WPAD_BUTTON_LEFT)  mappedButtons |= VPAD_BUTTON_LEFT;
    if (wHold & WPAD_BUTTON_RIGHT) mappedButtons |= VPAD_BUTTON_RIGHT;

    if (kpad.extensionType == WPAD_EXT_NUNCHUK || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK) {
        uint32_t nHold = kpad.nunchuk.hold;
        if (nHold & WPAD_NUNCHUK_BUTTON_Z) mappedButtons |= VPAD_BUTTON_ZL;
        if (nHold & WPAD_NUNCHUK_BUTTON_C) mappedButtons |= VPAD_BUTTON_L;
        float nx = clampf(kpad.nunchuk.stick.x, -1.0f, 1.0f);
        float ny = clampf(kpad.nunchuk.stick.y, -1.0f, 1.0f);
        if (std::fabs(nx) > 0.08f || std::fabs(ny) > 0.08f) {
            vpad.leftStick.x = nx;
            vpad.leftStick.y = ny;
        }
    }

    uint32_t prevVpadHold = vpad.hold;
    vpad.hold |= mappedButtons;
    vpad.trigger |= (vpad.hold & ~prevVpadHold);

    bool irValid = (kpad.posValid > 0);
    float sens = static_cast<float>(sIrSensitivity) / 100.0f;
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
        bool shouldTouch = sAlwaysTouch || ((wHold & WPAD_BUTTON_B) != 0);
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
        bool hasMotionPlus = (kpad.extensionType == WPAD_EXT_MPLUS || kpad.extensionType == WPAD_EXT_MPLUS_NUNCHUK);
        if (hasMotionPlus) {
            vpad.gyro.x = kpad.mplus.acc.x * sens;
            vpad.gyro.y = kpad.mplus.acc.z * sens;
            vpad.gyro.z = -kpad.mplus.acc.y * sens;
            vpad.angle.x = kpad.mplus.angles.x * sens;
            vpad.angle.y = kpad.mplus.angles.z * sens;
            vpad.angle.z = -kpad.mplus.angles.y * sens;
        } else {
            float rollAngle = irValid
                ? std::atan2(-kpad.angle.x, -kpad.angle.y)
                : clampf(-kpad.acc.x, -1.0f, 1.0f) * 1.57f;
            vpad.gyro.z = rollAngle * 1.5f * sens;
            vpad.angle.z = rollAngle * 0.35f * sens;
            if (irValid) {
                vpad.gyro.x = -irY * 1.5f;
                vpad.gyro.y = -irX * 1.5f;
                vpad.angle.x = -irY * 0.35f;
                vpad.angle.y = -irX * 0.35f;
            }
        }
    }
    return result;
}

WUPS_MUST_REPLACE(KPADReadEx, WUPS_LOADER_LIBRARY_PADSCORE, KPADReadEx);
WUPS_MUST_REPLACE(KPADRead, WUPS_LOADER_LIBRARY_PADSCORE, KPADRead);
WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
