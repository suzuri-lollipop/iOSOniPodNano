/*
 * n31_ui_tweak.c -> /usr/lib/libn31ui.dylib
 *
 * Lightweight, zero-per-frame-overhead UIKit / SpringBoard layout adapter for
 * iOS 4.2.1 running in Native 240x432 Zero-Copy mode on iPod nano 7G (N31).
 *
 * Activates ONLY when native hardware screen width < 300 px (no-op in 320x576 mode).
 *
 * What it fixes:
 *  1. SpringBoard Home Screen, Dock & Folders (SBIconListView / SBDockIconListView /
 *     SBFolderIconListView):
 *     Full original 59x59 icon size (ZERO icon downscaling!), 3 columns per row
 *     (3x3 Home Screen pages, 3-icon Dock, 3x3 Folders) with Apple-native spacing
 *     (X = 16, 90, 165; Y = 24, 121, 217) and Dock frame clamped to 240px.
 *  2. Lock Screen (SBAwayDateView / TPLCDView / SBAwayLockBar / TPBottomLockBar):
 *     Fits clock, date, and "slide to unlock" bar cleanly inside 240px.
 *  3. On-Screen Keyboard (UIKeyboard / UIPeripheralHostView):
 *     Keeps internal 320x216 keyplane geometry intact while applying 0.75x hardware GPU transform
 *     -> exact 240x162 edge-to-edge keyboard with ALL keys (Q..P, Backspace, Return) visible
 *     and 100% accurate touch hit-testing.
 *  4. Dialogs & Pickers (UIAlertView / UIActionSheet / UIPickerView / UIDatePicker):
 *     Scales >240 px popups & wheels cleanly to fit inside 240 px.
 *  5. Fixed-320px System Apps (Calculator, Weather, Stocks, Voice Memos, Clock, Calendar)
 *     and 3rd-party 320x480 apps/games:
 *     Reports virtual 320x576 (Apple fixed-width UIKit apps) or 320x480 (3rd-party games)
 *     and applies hardware MBX GPU 0.75x transform on UIWindow -> zero CPU downscale copy!
 */
#include <stdint.h>
#include <stddef.h>
extern char *getenv(const char *name);

static int n31_ci_contains(const char *hay, const char *ndl) {
    if (!hay || !ndl || !ndl[0]) return 0;
    for (const char *h = hay; *h; h++) {
        const char *a = h, *b = ndl;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
            if (ca != cb) break;
            a++; b++;
        }
        if (!*b) return 1;
    }
    return 0;
}

typedef void *id;
typedef void *Class;
typedef void *SEL;
typedef void *Method;
typedef void *IMP;
typedef signed char BOOL;

typedef struct { float x, y; } CGPoint;
typedef struct { float w, h; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { float a, b, c, d, tx, ty; } CGAffineTransform;
typedef struct { float m[16]; } CATransform3D;

extern Class objc_getClass(const char *name);
extern Class object_getClass(id obj);
extern Class class_getSuperclass(Class cls);
extern const char *class_getName(Class cls);
extern Class objc_allocateClassPair(Class superclass, const char *name, size_t extraBytes);
extern void objc_registerClassPair(Class cls);
extern SEL sel_registerName(const char *name);
extern id objc_msgSend(id self, SEL op, ...);
extern void objc_msgSend_stret(void *out, id self, SEL op, ...);
extern Method class_getInstanceMethod(Class cls, SEL name);
extern IMP method_getImplementation(Method m);
extern IMP method_setImplementation(Method m, IMP imp);
extern int class_addMethod(Class cls, SEL name, IMP imp, const char *types);
extern const char *method_getTypeEncoding(Method m);
extern int strcmp(const char *a, const char *b);
extern int strncmp(const char *a, const char *b, unsigned long n);
extern char *strstr(const char *a, const char *b);
extern int printf(const char *f, ...);
extern void *dlopen(const char *path, int mode);
extern void *dlsym(void *handle, const char *symbol);

/* Typed objc_msgSend helpers (ARMv6 soft-float ABI: structs >4B use stret!) */
#define MSG_ID(o, s)             ((id (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_ID1(o, s, a)         ((id (*)(id, SEL, id))objc_msgSend)((o), (s), (a))
#define MSG_ID2(o, s, a, b)      ((id (*)(id, SEL, id, id))objc_msgSend)((o), (s), (a), (b))
#define MSG_INT(o, s)            ((int (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_UINT(o, s)           ((unsigned int (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_FLT(o, s)            ((float (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_ID_UINT(o, s, u)     ((id (*)(id, SEL, unsigned int))objc_msgSend)((o), (s), (u))
#define MSG_CSTR(o, s)           ((const char *(*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_BOOL(o, s)           ((BOOL (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_BOOL1(o, s, a)       ((BOOL (*)(id, SEL, id))objc_msgSend)((o), (s), (a))
#define MSG_VOID(o, s)           ((void (*)(id, SEL))objc_msgSend)((o), (s))
#define MSG_VOID1(o, s, a)       ((void (*)(id, SEL, id))objc_msgSend)((o), (s), (a))
#define MSG_VOID2(o, s, a, b)    ((void (*)(id, SEL, id, id))objc_msgSend)((o), (s), (a), (b))
#define MSG_SET_INT(o, s, v)     ((void (*)(id, SEL, int))objc_msgSend)((o), (s), (v))
#define MSG_SET_RECT(o, s, r)    ((void (*)(id, SEL, CGRect))objc_msgSend)((o), (s), (r))
#define MSG_SET_PT(o, s, p)      ((void (*)(id, SEL, CGPoint))objc_msgSend)((o), (s), (p))
#define MSG_SET_XFORM(o, s, t)   ((void (*)(id, SEL, CGAffineTransform))objc_msgSend)((o), (s), (t))
#define MSG_SET_BOOL(o, s, b)    ((void (*)(id, SEL, BOOL))objc_msgSend)((o), (s), (b))

static inline id nsstr(const char *s) {
    return ((id (*)(id, SEL, const char *))objc_msgSend)(
        (id)objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), s ? s : "");
}

static inline id nsnum_int(int v) {
    return ((id (*)(id, SEL, int))objc_msgSend)(
        (id)objc_getClass("NSNumber"), sel_registerName("numberWithInt:"), v);
}

static id get_ivar_id(id obj, const char *name, size_t fallback_off) {
    if (!obj) return NULL;
    static void *(*fn_get_ivar)(id, const char *, void **) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_get_ivar = (void *(*)(id, const char *, void **))dlsym((void *)-2, "object_getInstanceVariable");
    }
    void *val = NULL;
    if (fn_get_ivar && fn_get_ivar(obj, name, &val)) {
        return (id)val;
    }
    return fallback_off ? *(id *)((uint8_t *)obj + fallback_off) : NULL;
}

static uint8_t get_ivar_bool(id obj, const char *name) {
    if (!obj) return 0;
    static void *(*fn_cls_ivar)(Class, const char *) = NULL;
    static long (*fn_ivar_off)(void *) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_cls_ivar = (void *(*)(Class, const char *))dlsym((void *)-2, "class_getInstanceVariable");
        fn_ivar_off = (long (*)(void *))dlsym((void *)-2, "ivar_getOffset");
    }
    if (fn_cls_ivar && fn_ivar_off) {
        void *iv = fn_cls_ivar(object_getClass(obj), name);
        if (iv) {
            long off = fn_ivar_off(iv);
            if (off > 0) return *((uint8_t *)obj + off);
        }
    }
    return 0;
}

static void set_ivar_id(id obj, const char *name, id val) {
    if (!obj) return;
    static void *(*fn_set_ivar)(id, const char *, void *) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_set_ivar = (void *(*)(id, const char *, void *))dlsym((void *)-2, "object_setInstanceVariable");
    }
    if (fn_set_ivar) {
        fn_set_ivar(obj, name, (void *)val);
    }
}

static inline CGRect msg_rect(id o, SEL s) {
    CGRect r;
    ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&r, o, s);
    return r;
}

static inline CGPoint msg_point(id o, SEL s) {
    CGPoint p;
    ((void (*)(CGPoint *, id, SEL))objc_msgSend_stret)(&p, o, s);
    return p;
}

static inline CGSize msg_size(id o, SEL s) {
    CGSize sz;
    ((void (*)(CGSize *, id, SEL))objc_msgSend_stret)(&sz, o, s);
    return sz;
}

static inline CGAffineTransform msg_xform(id o, SEL s) {
    CGAffineTransform t;
    ((void (*)(CGAffineTransform *, id, SEL))objc_msgSend_stret)(&t, o, s);
    return t;
}

static int n31_view_is_hidden(id v) {
    if (!v) return 1;
    SEL s = sel_registerName("isHidden");
    if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)s))
        return MSG_BOOL(v, s) ? 1 : 0;
    return 0;
}

static id n31_shared_application(void) {
    Class clsApp = objc_getClass("UIApplication");
    if (clsApp) {
        SEL s = sel_registerName("sharedApplication");
        if (MSG_BOOL1((id)clsApp, sel_registerName("respondsToSelector:"), (id)s))
            return MSG_ID((id)clsApp, s);
    }
    id *pUIApp = (id *)dlsym((void *)-2, "UIApp");
    return pUIApp ? *pUIApp : NULL;
}

static void n31_hw_set_backlight(float level);

static inline CGAffineTransform make_scale(float sx, float sy) {
    CGAffineTransform t = { sx, 0.0f, 0.0f, sy, 0.0f, 0.0f };
    return t;
}

static inline int is_kind_of(id obj, const char *cls_name) {
    if (!obj) return 0;
    Class c = object_getClass(obj);
    while (c) {
        const char *n = class_getName(c);
        if (n && strcmp(n, cls_name) == 0) return 1;
        c = class_getSuperclass(c);
    }
    return 0;
}

/* Scaling modes (also persisted per-bundleID in /var/mobile/Library/Preferences/com.n31.appscaling.plist) */
enum {
    N31_SCALE_NATIVE  = 0, /* Adaptive: Sharper Text (Native 240x432 UIKit reflow) */
    N31_SCALE_FILL    = 1, /* Scaled: Scale to Fill (320x480 @ 0.90x -> 288x432, clips 24px L/R) */
    N31_SCALE_FIT     = 2, /* Scaled: Scale to Fit (320x480 @ 0.75x -> 240x360, letterboxed) */
    N31_SCALE_STRETCH = 3, /* Scaled: Stretch to Fill (320x480 @ sx=0.75, sy=0.90 -> 240x432, no crop) */
    N31_SCALE_320X576 = 4, /* Legacy 320x576 @ 0.75x -> 240x432 */
    N31_SCALE_COMPAT  = 5, /* Adaptive: More Compatible (Native 240 width, 480->432 scaled height) */
    N31_SCALE_AUTO    = 99 /* Automatic (Native for built-in apps, Scale to Fill for 3rd-party) */
};

#define N31_SCALING_PLIST "/var/mobile/Library/Preferences/com.n31.appscaling.plist"

/* Mode flags determined once at constructor time */
static int gNativeMode = 0;      /* 1 if real HW screen is 240x432 */
static int gScaleWindowMode = 0; /* N31_SCALE_* */
static float gRealW = 240.0f;
static float gRealH = 432.0f;

static SEL sBounds, sFrame, sCenter, sSetFrame, sSetBounds, sSetCenter, sSetTransform, sSuperview, sSubviews, sWindow, sCount, sObjAtIdx, sConvertRectFrom, sSetClipsToBounds, sSetContentMode, sImageView;
static SEL sAreAnimationsEnabled, sSetAnimationsEnabled;
static Class gClsUIView = NULL;

/* Saved original IMPs */
static IMP gOrigScreenBounds = NULL;
static IMP gOrigScreenAppFrame = NULL;
static IMP gOrigWindowSetFrame = NULL;
static IMP gOrigWindowLayout = NULL;
static IMP gOrigWindowMakeKey = NULL;
static IMP gOrigKbdLayout = NULL;
static IMP gOrigKbdSetFrame = NULL;
static IMP gOrigKbdSetCenter = NULL;
static IMP gOrigKbdSetTransform = NULL;
static IMP gOrigSBKbdSetTransform = NULL;
static IMP gOrigSB3ButtonBarOrigin = NULL;
static IMP gOrigSB3IconListOrigin = NULL;
static IMP gOrigSB3IconListDefSize = NULL;
static IMP gOrigSB3ShowKbd = NULL;
static IMP gOrigSB3SearchShouldApps = NULL;
static int gInKbdFit = 0;
static IMP gOrigSBKbdLayout = NULL;
static IMP gOrigSBKbdSetFrame = NULL;
static IMP gOrigSBKbdSetCenter = NULL;
static IMP gOrigPeriphLayout = NULL;
static IMP gOrigPeriphSetFrame = NULL;
static IMP gOrigPeriphSetCenter = NULL;
static IMP gOrigAlertLayout = NULL;
static IMP gOrigAlertLayoutMethod = NULL;
static IMP gOrigAlertLayoutAnim = NULL;
static IMP gOrigAlertLayoutPopup = NULL;
static IMP gOrigAlertDidMoveToWin = NULL;
static IMP gOrigAlertPopoutDidStop = NULL;
static IMP gOrigAlertSetTransform = NULL;
static IMP gOrigAlertSetCenter = NULL;
static IMP gOrigModalLayout = NULL;
static IMP gOrigModalLayoutMethod = NULL;
static IMP gOrigModalLayoutAnim = NULL;
static IMP gOrigModalLayoutPopup = NULL;
static IMP gOrigModalDidMoveToWin = NULL;
static IMP gOrigModalPopoutDidStop = NULL;
static IMP gOrigModalSetTransform = NULL;
static IMP gOrigModalSetCenter = NULL;
static IMP gOrigAlertWinSetFrame = NULL;
static IMP gOrigAlertWinMakeKey = NULL;
static IMP gOrigSBNowPlayingSheetLayout = NULL;
static IMP gOrigSBNowPlayingSheetSetTransform = NULL;
static IMP gOrigSBNowPlayingSheetSetCenter = NULL;
static IMP gOrigKBRomanActivate = NULL;
static IMP gOrigKBRomanShowVariants = NULL;
static IMP gOrigKBRomanDeactivate = NULL;
static IMP gOrigSBSetBacklightLevel = NULL;
static IMP gOrigPrefsSetBacklightVal = NULL;
static IMP gOrigSheetLayout = NULL;
static IMP gOrigSheetSetTransform = NULL;
static IMP gOrigPickerLayout = NULL;
static IMP gOrigSBListTopInset = NULL;
static IMP gOrigSBListBotInset = NULL;
static IMP gOrigSBDockSetFrame = NULL;
static IMP gOrigSBWallpaperSetAlpha = NULL;
static IMP gOrigSBWallpaperChanged = NULL;
static IMP gOrigSBWallpaperResetImg = NULL;
static IMP gOrigSBRootListSetAlpha = NULL;
static IMP gOrigSBNowPlayingLayout = NULL;
static IMP gOrigSBMediaCtrlLayout = NULL;
static IMP gOrigPLTileDefZoom = NULL;
static IMP gOrigPLTileMinZoom = NULL;
static IMP gOrigPLTileAdjVOff = NULL;
static IMP gOrigKBKeyViewInit = NULL;
static IMP gOrigPrefsSpecifiers = NULL;
static IMP gOrigMPTransSizeThatFits = NULL;
static IMP gOrigMPTransLayout = NULL;
static IMP gOrigMPVolViewLayout = NULL;
static IMP gOrigNPPortraitLoad = NULL;
static IMP gOrigNPPortraitAppear = NULL;
static IMP gOrigNPAlbumLoad = NULL;
static IMP gOrigNPAlbumAppear = NULL;
static IMP gOrigCoverFlowInit = NULL;
static IMP gOrigCoverFlowPt = NULL;
static IMP gOrigSBSearchSetQuery = NULL;
static IMP gOrigSBSearchShouldDisplayApps = NULL;
static IMP gOrigSBSearchLayoutCorner = NULL;
static IMP gOrigSBSearchPromote = NULL;
static IMP gOrigCPPoolInit = NULL;
static id hook_cp_pool_init(id self, SEL _cmd, const char *label, unsigned long slotLength) {
    if (slotLength > 0 && slotLength < 10240)
        slotLength = 10240;
    return gOrigCPPoolInit ? ((id (*)(id, SEL, const char *, unsigned long))gOrigCPPoolInit)(self, _cmd, label, slotLength) : self;
}

static IMP gOrigAwayLock = NULL;
static IMP gOrigAwayUnderLock = NULL;
static IMP gOrigAwaySetLocked = NULL;
static IMP gOrigAwayFrontLocked4 = NULL;
static IMP gOrigAwayFrontLocked3 = NULL;
static IMP gOrigDevLocked = NULL;
static IMP gOrigDevBlocked = NULL;
static IMP gOrigDevLockedOrBlocked = NULL;
static IMP gOrigDevPasscode = NULL;

static int n31_dont_lock_ever(void) {
    /* Skip Lock Screen is ENABLED by default (skips Slide to Unlock while keeping
     * full Power-button Sleep/Wake working!). Users can re-enable Slide to Unlock
     * in Settings -> Advanced (writes N31SlideToUnlock=1 to com.n31.appscaling.plist). */
    static int cached_pref = -1; /* -1 = unset (default: skip slide to unlock), 0 = skip lock, 1 = show lock */
    static long last_mtime = -1;

    static uint8_t stbuf[160];
    int (*fn_stat)(const char *, void *) = (int (*)(const char *, void *))dlsym((void *)-2, "stat");
    long cur_mtime = -2;
    if (fn_stat && fn_stat(N31_SCALING_PLIST, stbuf) == 0) {
        long h = 17;
        for (int i = 24; i < 64; i++) h = h * 31 + stbuf[i];
        cur_mtime = h;
    }
    if (cur_mtime != last_mtime) {
        last_mtime = cur_mtime;
        cached_pref = -1;
        Class clsDict = objc_getClass("NSDictionary");
        Class nsCls = objc_getClass("NSString");
        if (clsDict && nsCls) {
            id path = ((id (*)(id, SEL, const char *))objc_msgSend)((id)nsCls, sel_registerName("stringWithUTF8String:"), N31_SCALING_PLIST);
            id d = path ? MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), path) : NULL;
            id k = ((id (*)(id, SEL, const char *))objc_msgSend)((id)nsCls, sel_registerName("stringWithUTF8String:"), "N31SlideToUnlock");
            id v = (d && k) ? MSG_ID1(d, sel_registerName("objectForKey:"), k) : NULL;
            if (v) cached_pref = ((int (*)(id, SEL))objc_msgSend)(v, sel_registerName("boolValue")) ? 1 : 0;
        }
    }
    if (cached_pref >= 0)
        return cached_pref ? 0 : 1; /* SlideToUnlock=YES -> normal lock (0); NO -> skip lock (1) */
    return 1; /* Default: Skip Slide to Unlock ON (Sleep/Wake still works normally!) */
}

static int n31_screenshot_mode(void) {
    /* Checks N31ScreenshotMode in com.n31.appscaling.plist (cached by stat hash),
     * OR kernel boot-arg n31_screenshot=1 (for NanoEmu --screenshot-mode). */
    static int boot_arg_ss = -1;
    if (boot_arg_ss < 0) {
        boot_arg_ss = 0;
        int (*fn_sysctl)(const char *, void *, size_t *, void *, size_t) =
            (int (*)(const char *, void *, size_t *, void *, size_t))dlsym((void *)-2, "sysctlbyname");
        if (fn_sysctl) {
            static char ba[256];
            size_t len = sizeof(ba) - 1;
            ba[0] = 0;
            if (fn_sysctl("kern.bootargs", ba, &len, NULL, 0) == 0 && len < sizeof(ba)) {
                ba[len] = 0;
                if (strstr(ba, "n31_screenshot=1")) boot_arg_ss = 1;
            }
        }
    }
    static int cached_pref = -1;
    static long last_mtime = -1;
    static uint8_t stbuf[160];
    int (*fn_stat)(const char *, void *) = (int (*)(const char *, void *))dlsym((void *)-2, "stat");
    long cur_mtime = -2;
    if (fn_stat && fn_stat(N31_SCALING_PLIST, stbuf) == 0) {
        long h = 17;
        for (int i = 24; i < 64; i++) h = h * 31 + stbuf[i];
        cur_mtime = h;
    }
    if (cur_mtime != last_mtime) {
        last_mtime = cur_mtime;
        cached_pref = -1;
        Class clsDict = objc_getClass("NSDictionary");
        Class nsCls = objc_getClass("NSString");
        if (clsDict && nsCls) {
            id path = ((id (*)(id, SEL, const char *))objc_msgSend)((id)nsCls, sel_registerName("stringWithUTF8String:"), N31_SCALING_PLIST);
            id d = path ? MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), path) : NULL;
            id k = ((id (*)(id, SEL, const char *))objc_msgSend)((id)nsCls, sel_registerName("stringWithUTF8String:"), "N31ScreenshotMode");
            id v = (d && k) ? MSG_ID1(d, sel_registerName("objectForKey:"), k) : NULL;
            if (v) cached_pref = ((int (*)(id, SEL))objc_msgSend)(v, sel_registerName("boolValue")) ? 1 : 0;
        }
    }
    if (cached_pref >= 0) return cached_pref;
    return boot_arg_ss;
}

/* ============================================================================
 * Status Bar Enhancements:
 *   1. iOS 7-10: Always display "iPod" carrier/device label on left (SBTelephonyManager
 *      is stubbed on N31 so stock _updateServiceItem leaves serviceString blank).
 *   2. Screenshot Mode (iOS 2-10, toggled in Settings -> Advanced -> Screenshot Mode
 *      or NanoEmu --screenshot-mode): pins clock to 9:41 (9:41 AM on iOS 2-6) and
 *      battery to 100% (unplugged / not charging).
 * ============================================================================ */
typedef struct {
    int ready;
    int valid;
    ptrdiff_t ivar_off;
    int n_items;
    int off_time;
    int off_service;
    int svc_extra_sz;
    int off_svc_type;
    int off_batt_cap;
    int off_batt_state;
    int off_batt_detail;
} N31SBDataLayout;

static N31SBDataLayout gAggLayout;
static N31SBDataLayout gDMgrLayout;
static id gLastSBAgg = NULL;
static id gLastSBDMgr = NULL;
static id gLastSBTimeView = NULL;

static void n31_parse_sb_data_layout(Class cls, N31SBDataLayout *L) {
    if (L->ready || !cls) return;
    L->ready = 1;
    void *(*fn_get_ivar)(Class, const char *) = (void *(*)(Class, const char *))dlsym((void *)-2, "class_getInstanceVariable");
    ptrdiff_t (*fn_ivar_off)(void *) = (ptrdiff_t (*)(void *))dlsym((void *)-2, "ivar_getOffset");
    const char *(*fn_ivar_enc)(void *) = (const char *(*)(void *))dlsym((void *)-2, "ivar_getTypeEncoding");
    if (!fn_get_ivar || !fn_ivar_off || !fn_ivar_enc) return;
    void *iv = fn_get_ivar(cls, "_data");
    if (!iv) return;
    const char *enc = fn_ivar_enc(iv);
    if (!enc) return;
    /* Parse itemIsEnabled array count from "{?=\"itemIsEnabled\"[25c]..." or "{?=[24c][64c]..." */
    const char *p = strstr(enc, "[");
    if (!p) return;
    p++;
    int n = 0;
    while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
    if (n < 16 || n > 64) return;
    L->ivar_off = fn_ivar_off(iv);
    L->n_items = n;
    L->off_time = n;
    int off_gsm = (n + 64 + 3) & ~3;
    L->off_service = off_gsm + 8; /* after gsmSignalStrengthRaw, gsmSignalStrengthBars */
    /* iOS 4 (n=22): serviceString[100] + serviceImageBlack[100] + serviceImageSilver[100] = 300
     * iOS 5 (n=23): serviceString[100] + serviceCrossfadeString[100] + serviceImages[3][100] = 500
     * iOS 6-10 (n>=24): serviceString[100] + serviceCrossfadeString[100] + serviceImages[2][100] = 400 */
    int svc_block_sz = 400;
    if (n <= 22 || strstr(enc, "serviceImageBlack")) svc_block_sz = 300;
    else if (n == 23 || strstr(enc, "[3[100c]]")) svc_block_sz = 500;
    L->svc_extra_sz = svc_block_sz - 100;
    L->off_svc_type = (L->off_service + svc_block_sz + 1024 + 3) & ~3;
    /* serviceContentType(4) + wifiRaw(4) + wifiBars(4) + dataNetworkType(4) */
    L->off_batt_cap = L->off_svc_type + 16;
    L->off_batt_state = L->off_batt_cap + 4;
    L->off_batt_detail = L->off_batt_state + 4;
    L->valid = 1;
}

static void n31_cstr_copy(char *dst, const char *src, int cap) {
    int i = 0;
    while (i < cap - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void n31_apply_sb_data_overrides(uint8_t *data, const N31SBDataLayout *L, int force_ipod, int is_ios7_plus) {
    if (!data || !L || !L->valid) return;
    if (force_ipod) {
        /* Item 3 = SignalStrength (hide cellular dots/bars), Item 4 = Service ("iPod") */
        if (L->n_items > 4) {
            data[3] = 0;
            data[4] = 1;
        }
        n31_cstr_copy((char *)(data + L->off_service), "iPod", 100);
        if (L->svc_extra_sz > 0) {
            for (int k = 0; k < L->svc_extra_sz; k++) data[L->off_service + 100 + k] = 0;
        }
        *(uint32_t *)(data + L->off_svc_type) = 0u; /* plain text (clears "Searching...") */
    }
    if (n31_screenshot_mode()) {
        data[0] = 1; /* Time item enabled */
        n31_cstr_copy((char *)(data + L->off_time), is_ios7_plus ? "9:41" : "9:41 AM", 64);
        *(int32_t *)(data + L->off_batt_cap) = 100;
        *(uint32_t *)(data + L->off_batt_state) = 0u; /* unplugged / not charging */
        n31_cstr_copy((char *)(data + L->off_batt_detail), "100%", 150);
    }
}

/* iOS 7-10: SBStatusBarStateAggregator hooks */
static IMP gOrigAggUpdateSvc = NULL;
static IMP gOrigAggUpdateSig = NULL;
static IMP gOrigAggUpdateTime = NULL;
static IMP gOrigAggUpdateBatt = NULL;
static IMP gOrigAggEndCoal = NULL;
static IMP gOrigAggShouldNotChg = NULL;

static void hook_agg_update_svc(id self, SEL _cmd) {
    gLastSBAgg = self;
    if (gOrigAggUpdateSvc) ((void (*)(id, SEL))gOrigAggUpdateSvc)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gAggLayout);
    if (gAggLayout.valid) {
        n31_apply_sb_data_overrides((uint8_t *)self + gAggLayout.ivar_off, &gAggLayout, 1, 1);
        ((void (*)(id, SEL, int))objc_msgSend)(self, sel_registerName("_notifyItemChanged:"), 4);
    }
}

static void hook_agg_update_sig(id self, SEL _cmd) {
    gLastSBAgg = self;
    if (gOrigAggUpdateSig) ((void (*)(id, SEL))gOrigAggUpdateSig)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gAggLayout);
    if (gAggLayout.valid) {
        ((uint8_t *)self + gAggLayout.ivar_off)[3] = 0;
    }
}

static void hook_agg_update_time(id self, SEL _cmd) {
    gLastSBAgg = self;
    if (gOrigAggUpdateTime) ((void (*)(id, SEL))gOrigAggUpdateTime)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gAggLayout);
    if (gAggLayout.valid && n31_screenshot_mode()) {
        n31_apply_sb_data_overrides((uint8_t *)self + gAggLayout.ivar_off, &gAggLayout, 1, 1);
        ((void (*)(id, SEL, int))objc_msgSend)(self, sel_registerName("_notifyItemChanged:"), 0);
    }
}

static void hook_agg_update_batt(id self, SEL _cmd) {
    gLastSBAgg = self;
    if (gOrigAggUpdateBatt) ((void (*)(id, SEL))gOrigAggUpdateBatt)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gAggLayout);
    if (gAggLayout.valid && n31_screenshot_mode()) {
        n31_apply_sb_data_overrides((uint8_t *)self + gAggLayout.ivar_off, &gAggLayout, 1, 1);
        ((void (*)(id, SEL, int))objc_msgSend)(self, sel_registerName("_notifyItemChanged:"), 8);
    }
}

static void hook_agg_end_coal(id self, SEL _cmd) {
    gLastSBAgg = self;
    n31_parse_sb_data_layout(object_getClass(self), &gAggLayout);
    if (gAggLayout.valid) {
        n31_apply_sb_data_overrides((uint8_t *)self + gAggLayout.ivar_off, &gAggLayout, 1, 1);
    }
    if (gOrigAggEndCoal) ((void (*)(id, SEL))gOrigAggEndCoal)(self, _cmd);
}

static BOOL hook_agg_should_not_chg(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 0;
    return gOrigAggShouldNotChg ? ((BOOL (*)(id, SEL))gOrigAggShouldNotChg)(self, _cmd) : 0;
}

/* iOS 4-6: SBStatusBarDataManager hooks */
static IMP gOrigDMgrPostData = NULL;
static IMP gOrigDMgrUpdateSvc = NULL;
static IMP gOrigDMgrUpdateSig = NULL;
static IMP gOrigDMgrShouldNotChg = NULL;

static void hook_dmgr_post_data(id self, SEL _cmd) {
    gLastSBDMgr = self;
    n31_parse_sb_data_layout(object_getClass(self), &gDMgrLayout);
    if (gDMgrLayout.valid) {
        n31_apply_sb_data_overrides((uint8_t *)self + gDMgrLayout.ivar_off, &gDMgrLayout, 1, 0);
    }
    if (gOrigDMgrPostData) ((void (*)(id, SEL))gOrigDMgrPostData)(self, _cmd);
}

static void hook_dmgr_update_svc(id self, SEL _cmd) {
    gLastSBDMgr = self;
    if (gOrigDMgrUpdateSvc) ((void (*)(id, SEL))gOrigDMgrUpdateSvc)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gDMgrLayout);
    if (gDMgrLayout.valid) {
        n31_apply_sb_data_overrides((uint8_t *)self + gDMgrLayout.ivar_off, &gDMgrLayout, 1, 0);
    }
}

static void hook_dmgr_update_sig(id self, SEL _cmd) {
    gLastSBDMgr = self;
    if (gOrigDMgrUpdateSig) ((void (*)(id, SEL))gOrigDMgrUpdateSig)(self, _cmd);
    n31_parse_sb_data_layout(object_getClass(self), &gDMgrLayout);
    if (gDMgrLayout.valid) {
        ((uint8_t *)self + gDMgrLayout.ivar_off)[3] = 0;
    }
}

static BOOL hook_dmgr_should_not_chg(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 0;
    return gOrigDMgrShouldNotChg ? ((BOOL (*)(id, SEL))gOrigDMgrShouldNotChg)(self, _cmd) : 0;
}

/* iOS 1-10: SBStatusBarTimeView + SBUIController + UIDevice battery hooks for Screenshot Mode */
static IMP gOrigSBTimeTile = NULL;
static IMP gOrigUIBattPct = NULL;
static IMP gOrigUIBattCurvedPct = NULL;
static IMP gOrigUIBattCapF = NULL;
static IMP gOrigUIIsOnAC = NULL;
static IMP gOrigUIIsCharging = NULL;
static IMP gOrigUIIsChargingSys = NULL;
static IMP gOrigUIDevBattLevel = NULL;
static IMP gOrigUIDevBattState = NULL;

static void hook_sb_time_tile(id self, SEL _cmd) {
    gLastSBTimeView = self;
    if (gOrigSBTimeTile) ((void (*)(id, SEL))gOrigSBTimeTile)(self, _cmd);
    if (n31_screenshot_mode()) {
        id old = get_ivar_id(self, "_time", 0);
        id fixed = nsstr("9:41 AM");
        if (fixed && old != fixed) {
            MSG_ID(fixed, sel_registerName("retain"));
            set_ivar_id(self, "_time", fixed);
            if (old) MSG_VOID(old, sel_registerName("release"));
        }
    }
}

static int hook_ui_batt_pct(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 100;
    return gOrigUIBattPct ? ((int (*)(id, SEL))gOrigUIBattPct)(self, _cmd) : 100;
}

static int hook_ui_batt_curved_pct(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 100;
    return gOrigUIBattCurvedPct ? ((int (*)(id, SEL))gOrigUIBattCurvedPct)(self, _cmd) : 100;
}

static float hook_ui_batt_cap_f(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 1.0f;
    return gOrigUIBattCapF ? ((float (*)(id, SEL))gOrigUIBattCapF)(self, _cmd) : 1.0f;
}

static BOOL hook_ui_is_on_ac(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 0;
    return gOrigUIIsOnAC ? ((BOOL (*)(id, SEL))gOrigUIIsOnAC)(self, _cmd) : 0;
}

static BOOL hook_ui_is_charging(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 0;
    return gOrigUIIsCharging ? ((BOOL (*)(id, SEL))gOrigUIIsCharging)(self, _cmd) : 0;
}

static BOOL hook_ui_is_charging_sys(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 0;
    return gOrigUIIsChargingSys ? ((BOOL (*)(id, SEL))gOrigUIIsChargingSys)(self, _cmd) : 0;
}

static float hook_uidev_batt_level(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 1.0f;
    return gOrigUIDevBattLevel ? ((float (*)(id, SEL))gOrigUIDevBattLevel)(self, _cmd) : 1.0f;
}

static int hook_uidev_batt_state(id self, SEL _cmd) {
    if (n31_screenshot_mode()) return 1; /* UIDeviceBatteryStateUnplugged (not charging) */
    return gOrigUIDevBattState ? ((int (*)(id, SEL))gOrigUIDevBattState)(self, _cmd) : 1;
}

static void n31_screenshot_mode_notify_cb(void *center, void *observer, void *name, const void *obj, void *info) {
    (void)center; (void)observer; (void)name; (void)obj; (void)info;
    if (gLastSBAgg) {
        MSG_VOID(gLastSBAgg, sel_registerName("beginCoalescentBlock"));
        MSG_VOID(gLastSBAgg, sel_registerName("_updateTimeItems"));
        MSG_VOID(gLastSBAgg, sel_registerName("_updateBatteryItems"));
        MSG_VOID(gLastSBAgg, sel_registerName("_updateServiceItem"));
        ((void (*)(id, SEL, int))objc_msgSend)(gLastSBAgg, sel_registerName("_notifyItemChanged:"), 0);
        ((void (*)(id, SEL, int))objc_msgSend)(gLastSBAgg, sel_registerName("_notifyItemChanged:"), 8);
        MSG_VOID(gLastSBAgg, sel_registerName("endCoalescentBlock"));
    }
    if (gLastSBDMgr) {
        if (MSG_BOOL1(gLastSBDMgr, sel_registerName("respondsToSelector:"), (id)sel_registerName("resetData")))
            MSG_VOID(gLastSBDMgr, sel_registerName("resetData"));
        if (MSG_BOOL1(gLastSBDMgr, sel_registerName("respondsToSelector:"), (id)sel_registerName("updateStatusBarItem:"))) {
            ((void (*)(id, SEL, int))objc_msgSend)(gLastSBDMgr, sel_registerName("updateStatusBarItem:"), 0);
            ((void (*)(id, SEL, int))objc_msgSend)(gLastSBDMgr, sel_registerName("updateStatusBarItem:"), 8);
        }
        if (MSG_BOOL1(gLastSBDMgr, sel_registerName("respondsToSelector:"), (id)sel_registerName("_postData")))
            MSG_VOID(gLastSBDMgr, sel_registerName("_postData"));
    }
    if (gLastSBTimeView) {
        MSG_VOID(gLastSBTimeView, sel_registerName("tile"));
        MSG_VOID(gLastSBTimeView, sel_registerName("setNeedsDisplay"));
    }
    Class uiCls = objc_getClass("SBUIController");
    if (uiCls) {
        id ui = MSG_ID((id)uiCls, sel_registerName("sharedInstance"));
        if (ui && MSG_BOOL1(ui, sel_registerName("respondsToSelector:"), (id)sel_registerName("updateBatteryState:"))) {
            MSG_VOID1(ui, sel_registerName("updateBatteryState:"), NULL);
        }
    }
}

/* Skip Slide to Unlock while preserving FULL Power-button Sleep/Wake!
 * On iOS 1-6: let SBAwayController lock/dim normally so pressing Power sleeps
 * the display; auto-unlock immediately on undimScreen (wake) or on non-dimmed boot. */
static IMP gOrigAwayUndim = NULL;
static IMP gOrigAwayUndimU = NULL;

static void n31_away_auto_unlock(id away) {
    if (!away || !n31_dont_lock_ever()) return;
    SEL s_isLocked = sel_registerName("isLocked");
    if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s_isLocked) &&
        !MSG_BOOL(away, s_isLocked))
        return;
    SEL s1 = sel_registerName("unlockWithSound:alertDisplay:isAutoUnlock:unlockType:");
    SEL s2 = sel_registerName("unlockWithSound:alertDisplay:");
    SEL s3 = sel_registerName("unlockWithSound:");
    SEL s4 = sel_registerName("setLocked:");
    if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s1)) {
        ((void (*)(id, SEL, BOOL, id, BOOL, int))objc_msgSend)(away, s1, 0, NULL, 1, 0);
    } else if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s2)) {
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(away, s2, 0, NULL);
    } else if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s3)) {
        ((void (*)(id, SEL, BOOL))objc_msgSend)(away, s3, 0);
    } else if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s4)) {
        ((void (*)(id, SEL, int))objc_msgSend)(away, s4, 0);
    }
}

static void hook_away_undim(id self, SEL _cmd) {
    if (gOrigAwayUndim) ((void (*)(id, SEL))gOrigAwayUndim)(self, _cmd);
    if (n31_dont_lock_ever()) n31_away_auto_unlock(self);
}

static void hook_away_undim_u(id self, SEL _cmd) {
    if (gOrigAwayUndimU) ((void (*)(id, SEL))gOrigAwayUndimU)(self, _cmd);
    if (n31_dont_lock_ever()) n31_away_auto_unlock(self);
}

static void hook_away_lock(id self, SEL _cmd) {
    /* Always run original lock so Power button turns off backlight/display! */
    if (gOrigAwayLock) ((void (*)(id, SEL))gOrigAwayLock)(self, _cmd);
}

static void hook_away_under_lock(id self, SEL _cmd) {
    if (gOrigAwayUnderLock) ((void (*)(id, SEL))gOrigAwayUnderLock)(self, _cmd);
}

static void hook_away_set_locked(id self, SEL _cmd, int locked) {
    if (gOrigAwaySetLocked) ((void (*)(id, SEL, int))gOrigAwaySetLocked)(self, _cmd, locked);
}

static int gBootSkipLockDone = 0;

static void hook_away_front_locked4(id self, SEL _cmd, int a, int b, int c, int d) {
    /* Skip only the initial boot auto-lock (c != 0); never swallow manual Power lock calls. */
    if (a && c && !gBootSkipLockDone && n31_dont_lock_ever()) {
        SEL sDim = sel_registerName("isDimmed");
        int dimmed = (MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sDim) && MSG_BOOL(self, sDim)) ? 1 : 0;
        if (!dimmed && !b) {
            gBootSkipLockDone = 1;
            return;
        }
    }
    if (a) gBootSkipLockDone = 1;
    if (gOrigAwayFrontLocked4) ((void (*)(id, SEL, int, int, int, int))gOrigAwayFrontLocked4)(self, _cmd, a, b, c, d);
}

static void hook_away_front_locked3(id self, SEL _cmd, int a, int b, int c) {
    /* Skip only the initial boot auto-lock (c != 0); keep manual Power locks intact. */
    if (a && c && !gBootSkipLockDone && n31_dont_lock_ever()) {
        SEL sDim = sel_registerName("isDimmed");
        int dimmed = (MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sDim) && MSG_BOOL(self, sDim)) ? 1 : 0;
        if (!dimmed && !b) {
            gBootSkipLockDone = 1;
            return;
        }
    }
    if (a) gBootSkipLockDone = 1;
    if (gOrigAwayFrontLocked3) ((void (*)(id, SEL, int, int, int))gOrigAwayFrontLocked3)(self, _cmd, a, b, c);
}

/* On iPod nano 7G there is no hardware AppleKeyStore / EffaceableStorage KeyBag.
 * Without /private/var/Keybags/systembag.kb, MobileKeyBag on iOS 4-10 reports
 * kMobileLockStateLocked / isPasswordProtected=YES even when NO passcode is set,
 * causing a bogus alphanumeric keyboard password prompt where any password unlocks! */
static int n31_has_real_keybag(void) {
    Class fmCls = objc_getClass("NSFileManager");
    if (!fmCls) return 0;
    id fm = MSG_ID((id)fmCls, sel_registerName("defaultManager"));
    if (!fm) return 0;
    id p = nsstr("/private/var/Keybags/systembag.kb");
    return p ? (((BOOL (*)(id, SEL, id))objc_msgSend)(fm, sel_registerName("fileExistsAtPath:"), p) ? 1 : 0) : 0;
}

static int n31_needs_keybag_bypass(void) {
    /* MobileKeyBag (/private/var/Keybags/systembag.kb) only exists on iOS 4+ (SBIconListView present).
     * On iOS 1-3, never bypass lock state when Skip Lock Screen is disabled! */
    if (!objc_getClass("SBIconListView")) return 0;
    return !n31_has_real_keybag();
}

static int hook_dev_locked(id self, SEL _cmd) {
    /* On iOS 1-3 (!SBIconListView), never spoof isDeviceLocked=0 so SBAwayController sleep/dim
     * state transitions work natively; on iOS 4+, bypass missing KeyBag / Skip Lock passcode. */
    if (objc_getClass("SBIconListView") && (n31_dont_lock_ever() || n31_needs_keybag_bypass())) return 0;
    return gOrigDevLocked ? ((int (*)(id, SEL))gOrigDevLocked)(self, _cmd) : 0;
}

static int hook_dev_blocked(id self, SEL _cmd) {
    if (objc_getClass("SBIconListView") && (n31_dont_lock_ever() || n31_needs_keybag_bypass())) return 0;
    return gOrigDevBlocked ? ((int (*)(id, SEL))gOrigDevBlocked)(self, _cmd) : 0;
}

static int hook_dev_locked_or_blocked(id self, SEL _cmd) {
    if (objc_getClass("SBIconListView") && (n31_dont_lock_ever() || n31_needs_keybag_bypass())) return 0;
    return gOrigDevLockedOrBlocked ? ((int (*)(id, SEL))gOrigDevLockedOrBlocked)(self, _cmd) : 0;
}

static int hook_dev_passcode(id self, SEL _cmd) {
    if (objc_getClass("SBIconListView") && (n31_dont_lock_ever() || n31_needs_keybag_bypass())) return 0;
    return gOrigDevPasscode ? ((int (*)(id, SEL))gOrigDevPasscode)(self, _cmd) : 0;
}

static IMP gOrigSBScreenshotDone = NULL;
static IMP gOrigAwayLockLayout = NULL;
static IMP gOrigAwayDateLayout = NULL;
static IMP gOrigTPLockLayout = NULL;
static IMP gOrigTPLCDLayout = NULL;

static IMP swizzle_inst(const char *cls_name, const char *sel_name, IMP new_imp) {
    Class c = objc_getClass(cls_name);
    if (!c) return NULL;
    SEL s = sel_registerName(sel_name);
    Method m = class_getInstanceMethod(c, s);
    if (!m) return NULL;
    /* Ensure subclass has its own method entry before replacing IMP so we don't clobber superclass */
    IMP orig = method_getImplementation(m);
    const char *enc = method_getTypeEncoding(m);
    if (class_addMethod(c, s, new_imp, enc ? enc : "v@:")) {
        return orig;
    }
    return method_setImplementation(m, new_imp);
}

static IMP swizzle_cls(const char *cls_name, const char *sel_name, IMP new_imp) {
    Class c = objc_getClass(cls_name);
    if (!c) return NULL;
    Class meta = object_getClass((id)c);
    if (!meta) return NULL;
    SEL s = sel_registerName(sel_name);
    Method m = class_getInstanceMethod(meta, s);
    if (!m) return NULL;
    IMP orig = method_getImplementation(m);
    const char *enc = method_getTypeEncoding(m);
    if (class_addMethod(meta, s, new_imp, enc ? enc : "I@:i")) {
        return orig;
    }
    return method_setImplementation(m, new_imp);
}

/* ============================================================================
 * 1. SpringBoard Home Screen, Dock & Folders (Native 240x432, Full-Size 59x59 Icons!)
 * ============================================================================ */
static unsigned int hook_sb_cols_3(id self, SEL _cmd, int orientation) {
    (void)self; (void)_cmd; (void)orientation;
    return 3u;
}

static unsigned int hook_sb_rows_3(id self, SEL _cmd, int orientation) {
    (void)self; (void)_cmd; (void)orientation;
    return 3u;
}

static float hook_sb_list_top_inset(id self, SEL _cmd) {
    if (is_kind_of(self, "SBDockIconListView") || is_kind_of(self, "SBFolderIconListView")) {
        return gOrigSBListTopInset ? ((float (*)(id, SEL))gOrigSBListTopInset)(self, _cmd) : 11.0f;
    }
    return 24.0f;
}

static float hook_sb_list_bot_inset(id self, SEL _cmd) {
    if (is_kind_of(self, "SBDockIconListView") || is_kind_of(self, "SBFolderIconListView")) {
        return gOrigSBListBotInset ? ((float (*)(id, SEL))gOrigSBListBotInset)(self, _cmd) : 10.0f;
    }
    return 12.0f;
}

static void hook_sb_dock_set_frame(id self, SEL _cmd, CGRect f) {
    /* SBDockIconListView _updateForOrientation: sizes itself from 320px SBDockBG.png!
     * Clamp width to gRealW (240px) so 3 full-size 59x59 icons center cleanly at X=16,90,165. */
    if (f.size.w > gRealW) {
        f.size.w = gRealW;
    }
    if (gOrigSBDockSetFrame) {
        ((void (*)(id, SEL, CGRect))gOrigSBDockSetFrame)(self, _cmd, f);
    }
}

static void hook_sb_wallpaper_set_alpha(id self, SEL _cmd, float alpha) {
    /* Snap tiny Page 2 -> Page 1 bounce-overshoot alpha dips (0.95 < alpha < 1.0) to 1.0
     * so QuartzCore never allocates a transient group-opacity FBO on overshoot, while
     * preserving genuine Spotlight dimming (alpha <= 0.95). */
    if (alpha > 0.95f && alpha < 1.0f) alpha = 1.0f;
    if (gOrigSBWallpaperSetAlpha) {
        ((void (*)(id, SEL, float))gOrigSBWallpaperSetAlpha)(self, _cmd, alpha);
    }
}

static void hook_sb_rootlist_set_alpha(id self, SEL _cmd, float alpha) {
    /* SBIconController adjustIconListAlpha also dips rootIconListAtIndex:0 alpha on
     * Page 2 -> Page 1 overshoot; clamp the same near-1.0 overshoot band cleanly. */
    if (alpha > 0.95f && alpha < 1.0f) alpha = 1.0f;
    if (gOrigSBRootListSetAlpha) {
        ((void (*)(id, SEL, float))gOrigSBRootListSetAlpha)(self, _cmd, alpha);
    }
}

/* iOS 6 Home Screen GPU overdraw optimization (100% pixel-identical):
 * Each SBRootIconListView draws 9 icons x (103x103 shadow + 57x57 icon + label = ~36
 * blended quads, ~240K pixels = ~7 ms on 171 MHz PowerVR MBX Lite). Enabling
 * CALayer.shouldRasterize on SBRootIconListView & SBDockIconListView collapses all 36
 * blended quads per page into 1 cached GPU FBO texture (~70K px), cutting real-silicon
 * Home Screen & Home Swipe hw_isp from ~15 ms down to ~7-8 ms (locked 60 FPS!).
 * Automatically disabled during app-launch scatter animations and wiggle/edit mode. */
static int gSBRastEditing = 0;
static IMP gOrigSBListLayoutIcons = NULL;
static IMP gOrigSBListLayoutIfNeeded = NULL;
static IMP gOrigSBListSetFrame = NULL;
static IMP gOrigSBListScatter = NULL;
static IMP gOrigSBListUnscatterStop = NULL;
static IMP gOrigSBIconCtrlSetEditing = NULL;
static IMP gOrigSBIconCtrlWillBeginDrag = NULL;

static void n31_apply_icon_list_rasterize(id listView, int enable) {
    if (!listView) return;
    if (!is_kind_of(listView, "SBIconListView") || is_kind_of(listView, "SBFolderIconListView"))
        return;
    static SEL sLayer = NULL, sSetRast = NULL, sShouldRast = NULL, sSetRastScale = NULL, sSetMasks = NULL;
    if (!sLayer) {
        sLayer        = sel_registerName("layer");
        sSetRast      = sel_registerName("setShouldRasterize:");
        sShouldRast   = sel_registerName("shouldRasterize");
        sSetRastScale = sel_registerName("setRasterizationScale:");
        sSetMasks     = sel_registerName("setMasksToBounds:");
    }
    id lyr = MSG_ID(listView, sLayer);
    if (!lyr) return;
    int on = (enable && !gSBRastEditing) ? 1 : 0;
    /* Skip redundant property writes so drag/layout hooks never invalidate and re-bake
     * already-cached icon-list FBO textures on every Home Screen swipe! */
    if (MSG_BOOL(lyr, sShouldRast) == on) return;
    /* Clip strictly to page width (240px <= 256px POT!) so off-screen icon shadow
     * padding never inflates rasterized FBO width from 256px -> 512px (2x GPU RAM!). */
    if (on)
        MSG_SET_BOOL(lyr, sSetMasks, 1);
    MSG_SET_BOOL(lyr, sSetRast, on);
    if (on)
        ((void (*)(id, SEL, float))objc_msgSend)(lyr, sSetRastScale, 1.0f);
}

static void n31_rasterize_all_icon_lists(id iconCtrl, int enable) {
    if (!iconCtrl) return;
    SEL sResp = sel_registerName("respondsToSelector:");
    SEL sDock = sel_registerName("dock");
    if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(iconCtrl, sResp, sDock))
        n31_apply_icon_list_rasterize(MSG_ID(iconCtrl, sDock), enable);
    SEL sCnt = sel_registerName("iconListCount");
    SEL sAt  = sel_registerName("rootIconListAtIndex:");
    if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(iconCtrl, sResp, sAt))
        sAt = sel_registerName("iconListAtIndex:");
    if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(iconCtrl, sResp, sCnt) &&
        ((BOOL (*)(id, SEL, SEL))objc_msgSend)(iconCtrl, sResp, sAt)) {
        unsigned n = MSG_UINT(iconCtrl, sCnt);
        for (unsigned i = 0; i < n && i < 12; i++)
            n31_apply_icon_list_rasterize(MSG_ID_UINT(iconCtrl, sAt, i), enable);
    }
}

static void hook_sb_list_layout_icons(id self, SEL _cmd) {
    if (gOrigSBListLayoutIcons)
        ((void (*)(id, SEL))gOrigSBListLayoutIcons)(self, _cmd);
    static SEL sIsScattered = NULL;
    if (!sIsScattered) sIsScattered = sel_registerName("isScattered");
    int sc = MSG_BOOL(self, sIsScattered);
    n31_apply_icon_list_rasterize(self, !sc);
}

static void hook_sb_list_layout_if_needed(id self, SEL _cmd, double dur, BOOL domino) {
    if (gOrigSBListLayoutIfNeeded)
        ((void (*)(id, SEL, double, BOOL))gOrigSBListLayoutIfNeeded)(self, _cmd, dur, domino);
    static SEL sIsScattered = NULL;
    if (!sIsScattered) sIsScattered = sel_registerName("isScattered");
    int sc = MSG_BOOL(self, sIsScattered);
    n31_apply_icon_list_rasterize(self, !sc);
}

static void hook_sb_list_set_frame(id self, SEL _cmd, CGRect f) {
    if (gOrigSBListSetFrame)
        ((void (*)(id, SEL, CGRect))gOrigSBListSetFrame)(self, _cmd, f);
    static SEL sIsScattered = NULL;
    if (!sIsScattered) sIsScattered = sel_registerName("isScattered");
    int sc = MSG_BOOL(self, sIsScattered);
    n31_apply_icon_list_rasterize(self, !sc);
}

static void hook_sb_list_scatter(id self, SEL _cmd, double dur, double delay) {
    n31_apply_icon_list_rasterize(self, 0);
    if (gOrigSBListScatter)
        ((void (*)(id, SEL, double, double))gOrigSBListScatter)(self, _cmd, dur, delay);
}

static void hook_sb_list_unscatter_stop(id self, SEL _cmd) {
    if (gOrigSBListUnscatterStop)
        ((void (*)(id, SEL))gOrigSBListUnscatterStop)(self, _cmd);
    n31_apply_icon_list_rasterize(self, 1);
}

static void hook_sb_iconctrl_set_editing(id self, SEL _cmd, BOOL editing) {
    gSBRastEditing = editing ? 1 : 0;
    if (gOrigSBIconCtrlSetEditing)
        ((void (*)(id, SEL, BOOL))gOrigSBIconCtrlSetEditing)(self, _cmd, editing);
    n31_rasterize_all_icon_lists(self, !gSBRastEditing);
}

static void hook_sb_iconctrl_will_begin_drag(id self, SEL _cmd, id sv) {
    if (!gSBRastEditing)
        n31_rasterize_all_icon_lists(self, 1);
    if (gOrigSBIconCtrlWillBeginDrag)
        ((void (*)(id, SEL, id))gOrigSBIconCtrlWillBeginDrag)(self, _cmd, sv);
}

static void mark_wallpaper_opaque(id self) {
    /* Zero-visual-compromise optimization: preserve stock iOS 4 wallpaper gradients,
     * icon drop shadows, and dock reflections; only mark the full-bleed wallpaper
     * view + its CALayer opaque=YES so MBX skips blending against the clear buffer. */
    SEL sSetOpaque = sel_registerName("setOpaque:");
    MSG_SET_BOOL(self, sSetOpaque, 1);
    id lyr = MSG_ID(self, sel_registerName("layer"));
    if (lyr) MSG_SET_BOOL(lyr, sSetOpaque, 1);
}

static void hook_sb_wallpaper_reset_img(id self, SEL _cmd) {
    if (gOrigSBWallpaperResetImg) {
        ((void (*)(id, SEL))gOrigSBWallpaperResetImg)(self, _cmd);
    }
    mark_wallpaper_opaque(self);
}

static void hook_sb_wallpaper_changed(id self, SEL _cmd) {
    if (gOrigSBWallpaperChanged) {
        ((void (*)(id, SEL))gOrigSBWallpaperChanged)(self, _cmd);
    }
    /* SBWallpaperView _wallpaperChanged only reloads the image and skips aspect-fill
     * layout (_setOrientation:duration:force:YES), leaving stale contentsRect/top gap. */
    MSG_SET_INT(self, sSetContentMode, 2 /* UIViewContentModeScaleAspectFill */);
    MSG_SET_BOOL(self, sSetClipsToBounds, 1);
    CGRect full = { { 0.0f, 0.0f }, { gRealW, gRealH } };
    MSG_SET_RECT(self, sSetFrame, full);
    int orient = *(int *)((uint8_t *)self + 0x30);
    SEL sSetOrient = sel_registerName("_setOrientation:duration:force:");
    ((void (*)(id, SEL, int, double, BOOL))objc_msgSend)(self, sSetOrient, orient, 0.0, 1);
    mark_wallpaper_opaque(self);
}

/* Multitasking Bar: 3 icons per page + setFrame:-only media controls layout (ZERO transforms!) */
static unsigned int hook_switcher_icons_per_page(id self, SEL _cmd, int orientation) {
    (void)self; (void)_cmd; (void)orientation;
    return 3u;
}

static unsigned int hook_switcher_count_for_width(id self, SEL _cmd, float w) {
    (void)self; (void)_cmd; (void)w;
    return 3u;
}

static void set_btn_aspect_fit(id btn) {
    if (!btn) return;
    MSG_SET_INT(btn, sSetContentMode, 1 /* UIViewContentModeScaleAspectFit */);
    id iv = MSG_ID(btn, sImageView);
    if (iv) MSG_SET_INT(iv, sSetContentMode, 1);
}

static void hook_sb_nowplaying_layout(id self, SEL _cmd) {
    if (gOrigSBNowPlayingLayout) {
        ((void (*)(id, SEL))gOrigSBNowPlayingLayout)(self, _cmd);
    }
    CGRect barB = msg_rect(self, sBounds);
    /* Use dynamic ivar lookup ONLY (fallback=0!) — iOS 4 and iOS 6 have different
     * ivar names and offsets (iOS 6 offset 0x30 is int _toggleType, not an id!). */
    id lockCont = get_ivar_id(self, "_toggleButtonContainer", 0);
    if (!lockCont) lockCont = get_ivar_id(self, "_orientationLockContainer", 0);
    id lockBtn  = get_ivar_id(self, "_toggleButton", 0);
    if (!lockBtn)  lockBtn  = get_ivar_id(self, "_orientationLockButton", 0);
    id mediaV   = get_ivar_id(self, "_mediaView", 0);
    id npIcon   = get_ivar_id(self, "_nowPlayingIconView", 0);
    if (!npIcon)   npIcon   = get_ivar_id(self, "_nowPlayingIcon", 0);
    id volSlider = get_ivar_id(self, "_volumeSlider", 0);
    id brSlider  = get_ivar_id(self, "_brightnessSlider", 0);
    id volImg    = get_ivar_id(self, "_volumeImage", 0);
    id brImg     = get_ivar_id(self, "_brightnessImage", 0);

    /* Symmetric 240px layout: 8 + 59(lock) + 5 + 96(media) + 5 + 59(music) + 8 = 240px!
     * Both icons are IDENTICAL 59x59 size and locked to the EXACT same Y coordinate.
     * On iOS 6 (two 240px pages inside SBNowPlayingBarView: page 0 = sliders, page 1 = media,
     * or single 240px page), preserve the page origin X if mediaV was placed past x>=200. */
    float mediaPageX = 0.0f;
    if (barB.size.w > 300.0f && mediaV) {
        CGRect omf = msg_rect(mediaV, sFrame);
        if (omf.origin.x >= 200.0f) mediaPageX = gRealW;
    }
    float iconY = (barB.size.h > 60.0f) ? (barB.size.h - 59.0f) * 0.5f : 12.0f;
    if (npIcon) {
        CGRect nf = msg_rect(npIcon, sFrame);
        if (nf.origin.y > 0.0f && nf.origin.y < barB.size.h - 40.0f) {
            iconY = nf.origin.y;
        }
        nf.origin.x = mediaPageX + 173.0f;
        nf.origin.y = iconY;
        MSG_SET_RECT(npIcon, sSetFrame, nf);
    }
    if (lockCont) {
        CGRect nlf = { { mediaPageX + 8.0f, iconY }, { 59.0f, 59.0f } };
        MSG_SET_RECT(lockCont, sSetFrame, nlf);
        MSG_SET_BOOL(lockCont, sSetClipsToBounds, 1);
        id lsubs = MSG_ID(lockCont, sSubviews);
        if (lsubs) {
            unsigned int n = MSG_UINT(lsubs, sCount);
            for (unsigned int i = 0; i < n; i++) {
                id sv = MSG_ID_UINT(lsubs, sObjAtIdx, i);
                if (sv) {
                    CGRect sf = { { 0.0f, 0.0f }, { 59.0f, 59.0f } };
                    MSG_SET_RECT(sv, sSetFrame, sf);
                    MSG_SET_INT(sv, sSetContentMode, 1);
                }
            }
        }
    }
    if (lockBtn) {
        CGRect bf = { { 0.0f, 0.0f }, { 59.0f, 59.0f } };
        MSG_SET_RECT(lockBtn, sSetFrame, bf);
        set_btn_aspect_fit(lockBtn);
    }
    if (mediaV) {
        CGRect mf = msg_rect(mediaV, sFrame);
        mf.origin.x = mediaPageX + 72.0f;
        mf.origin.y = iconY;
        mf.size.w = 96.0f;
        mf.size.h = 59.0f;
        MSG_SET_RECT(mediaV, sSetFrame, mf);
    }
    /* Fit iOS 6 volume / brightness sliders cleanly inside their 240px page */
    id sliders[2] = { brSlider, volSlider };
    id imgs[2]    = { brImg, volImg };
    for (int i = 0; i < 2; i++) {
        if (!sliders[i]) continue;
        CGRect sf = msg_rect(sliders[i], sFrame);
        float pageX = (barB.size.w > 300.0f && sf.origin.x >= 200.0f) ? gRealW : 0.0f;
        float iconW = 0.0f;
        if (imgs[i]) {
            CGRect imf = msg_rect(imgs[i], sFrame);
            imf.origin.x = pageX + 10.0f;
            MSG_SET_RECT(imgs[i], sSetFrame, imf);
            iconW = imf.size.w + 8.0f;
        }
        sf.origin.x = pageX + 10.0f + iconW;
        sf.size.w = gRealW - 20.0f - iconW;
        if (sf.size.w < 120.0f) sf.size.w = 120.0f;
        MSG_SET_RECT(sliders[i], sSetFrame, sf);
    }
}

static void hook_sb_mediactrl_layout(id self, SEL _cmd) {
    if (gOrigSBMediaCtrlLayout) {
        ((void (*)(id, SEL))gOrigSBMediaCtrlLayout)(self, _cmd);
    }
    CGRect selfB = msg_rect(self, sBounds);
    float w = (selfB.size.w > 40.0f && selfB.size.w <= 120.0f) ? selfB.size.w : 96.0f;
    float midY = (selfB.size.h > 30.0f) ? (selfB.size.h * 0.5f) : 29.5f;

    id prevB  = get_ivar_id(self, "_prevButton", 0);
    id playB  = get_ivar_id(self, "_playButton", 0);
    id nextB  = get_ivar_id(self, "_nextButton", 0);
    id airB   = get_ivar_id(self, "_airPlayButton", 0);
    id trkLbl = get_ivar_id(self, "_trackLabel", 0);
    id oriLbl = get_ivar_id(self, "_toggleLabel", 0);
    if (!oriLbl) oriLbl = get_ivar_id(self, "_orientationLabel", 0);
    uint8_t airVis = get_ivar_bool(self, "_isAirPlayVisible");

    if (airVis && airB) {
        float bw = 24.0f, y = midY - bw * 0.5f;
        id btns[4] = { prevB, playB, nextB, airB };
        for (int i = 0; i < 4; i++) {
            if (btns[i]) {
                CGRect r = { { i * 24.0f, y }, { bw, bw } };
                MSG_SET_RECT(btns[i], sSetFrame, r);
                set_btn_aspect_fit(btns[i]);
            }
        }
    } else {
        /* 3 crisp 30x30 buttons with 3px spacing (30+3+30+3+30 = 96px), dead-center on icon midY! */
        float bw = 30.0f, y = midY - bw * 0.5f;
        id btns[3] = { prevB, playB, nextB };
        float xs[3] = { 0.0f, 33.0f, 66.0f };
        for (int i = 0; i < 3; i++) {
            if (btns[i]) {
                CGRect r = { { xs[i], y }, { bw, bw } };
                MSG_SET_RECT(btns[i], sSetFrame, r);
                set_btn_aspect_fit(btns[i]);
            }
        }
    }
    if (trkLbl) {
        CGRect f = msg_rect(trkLbl, sFrame);
        f.origin.x = 0.0f; f.size.w = w;
        MSG_SET_RECT(trkLbl, sSetFrame, f);
    }
    if (oriLbl) {
        CGRect f = msg_rect(oriLbl, sFrame);
        f.origin.x = 0.0f; f.size.w = w;
        MSG_SET_RECT(oriLbl, sSetFrame, f);
    }
}

/* Instant Spotlight local app search promotion on every keystroke */
static BOOL hook_sb_search_should_display_apps(id self, SEL _cmd) {
    id apps = get_ivar_id(self, "_matchingLaunchingIcons", 0);
    if (apps && MSG_UINT(apps, sCount) > 0) return 1;
    return gOrigSBSearchShouldDisplayApps
        ? ((BOOL (*)(id, SEL))gOrigSBSearchShouldDisplayApps)(self, _cmd) : 0;
}

static BOOL hook_sb_search_set_query(id self, SEL _cmd, id q) {
    *((char *)self + 0x1c) = 1; /* _querySearchDomainsIncludesApplications */
    BOOL ret = gOrigSBSearchSetQuery
        ? ((BOOL (*)(id, SEL, id))gOrigSBSearchSetQuery)(self, _cmd, q) : 1;

    const char *qutf = (q && MSG_UINT(q, sel_registerName("length")) > 0)
        ? MSG_CSTR(q, sel_registerName("UTF8String")) : NULL;
    id acc = *(id *)((char *)self + 0x44); /* _accumulatingLaunchingIcons */
    if (qutf && qutf[0] && (!acc || MSG_UINT(acc, sCount) == 0)) {
        Class clsModel = objc_getClass("SBIconModel");
        Class clsMArr  = objc_getClass("NSMutableArray");
        id model = clsModel ? MSG_ID((id)clsModel, sel_registerName("sharedInstance")) : NULL;
        id icons = model ? MSG_ID(model, sel_registerName("leafIcons")) : NULL;
        if (icons && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(icons, sel_registerName("respondsToSelector:"), sel_registerName("allObjects"))) {
            icons = MSG_ID(icons, sel_registerName("allObjects"));
        }
        if (icons && clsMArr) {
            id arr = MSG_ID(MSG_ID((id)clsMArr, sel_registerName("alloc")), sel_registerName("init"));
            unsigned int n = MSG_UINT(icons, sCount);
            SEL sObjAtIdx = sel_registerName("objectAtIndex:");
            SEL sDispName = sel_registerName("displayName");
            SEL sUTF8     = sel_registerName("UTF8String");
            SEL sAddObj   = sel_registerName("addObject:");
            for (unsigned int i = 0; i < n; i++) {
                id icon = ((id (*)(id, SEL, unsigned int))objc_msgSend)(icons, sObjAtIdx, i);
                id dn = icon ? MSG_ID(icon, sDispName) : NULL;
                const char *s = dn ? MSG_CSTR(dn, sUTF8) : NULL;
                if (s && n31_ci_contains(s, qutf)) {
                    ((void (*)(id, SEL, id))objc_msgSend)(arr, sAddObj, icon);
                }
            }
            if (acc) MSG_VOID(acc, sel_registerName("release"));
            *(id *)((char *)self + 0x44) = arr;
        }
    }

    MSG_VOID(self, sel_registerName("_promoteAccumulatedApplicationResults"));
    *((char *)self + 0x24) = 0; /* invalidate _sectionToGroupMapIsValid */
    MSG_VOID(self, sel_registerName("_updateSectionToGroupMap"));
    if (*(int *)((char *)self + 0x28) == 0) {
        *(int *)((char *)self + 0x2c) = 0; /* _applicationsSectionIndex = 0 */
    }
    id apps = *(id *)((char *)self + 0x40); /* _matchingLaunchingIcons */
    if (apps && MSG_UINT(apps, sCount) > 0) {
        *((char *)self + 0x50) = 1; /* _hasResults */
        *((char *)self + 0x51) = 1; /* _queryFinished */
    }
    MSG_VOID(self, sel_registerName("_sendUpdateNotification"));
    return ret;
}

/* Prevent async searchd completion from wiping already-promoted local app results
 * when _accumulatingLaunchingIcons (+0x44) was already promoted to +0x40! */
static void hook_sb_search_promote(id self, SEL _cmd) {
    id q   = *(id *)((char *)self + 0x04); /* _queryString */
    id cur = *(id *)((char *)self + 0x40); /* _matchingLaunchingIcons */
    id acc = *(id *)((char *)self + 0x44); /* _accumulatingLaunchingIcons */
    if (!acc && q && MSG_UINT(q, sel_registerName("length")) > 0 && cur && MSG_UINT(cur, sCount) > 0) {
        return;
    }
    if (gOrigSBSearchPromote) {
        ((void (*)(id, SEL))gOrigSBSearchPromote)(self, _cmd);
    }
}

static void hook_sb_screenshot_done(id self, SEL _cmd, id img, id err, void *ctx) {
    if (err) {
        id desc = MSG_ID(err, sel_registerName("description"));
        const char *ds = desc ? MSG_CSTR(desc, sel_registerName("UTF8String")) : "?";
        printf("N31UI: screenshot SAVE ERROR img=%p err=%s\n", img, ds ? ds : "?");
    } else {
        printf("N31UI: screenshot SAVED OK img=%p\n", img);
    }
    if (gOrigSBScreenshotDone) {
        ((void (*)(id, SEL, id, id, void *))gOrigSBScreenshotDone)(self, _cmd, img, err, ctx);
    }
}

/* Hide SBSearchView._roundedCornersView (4.x) / _roundedCornerView (3.x) whose 4x
 * CALayer.mask corners trigger an offscreen MBX FBO pass that blanks Spotlight results.
 * ALWAYS look up by ivar name so 3.1.3 (+0x24) never hides _tableView (+0x2c)! */
static void hook_sb_search_layout_corner(id self, SEL _cmd) {
    if (gOrigSBSearchLayoutCorner) {
        ((void (*)(id, SEL))gOrigSBSearchLayoutCorner)(self, _cmd);
    }
    static SEL sSetHidden = NULL, sSetAlpha = NULL, sLayer = NULL, sSetCR = NULL;
    if (!sSetHidden) {
        sSetHidden = sel_registerName("setHidden:");
        sSetAlpha  = sel_registerName("setAlpha:");
        sLayer     = sel_registerName("layer");
        sSetCR     = sel_registerName("setCornerRadius:");
    }
    id corners = get_ivar_id(self, "_roundedCornersView", 0);
    if (!corners) corners = get_ivar_id(self, "_roundedCornerView", 0);
    if (!corners) corners = get_ivar_id(self, "_cornerView", 0);
    if (corners) {
        MSG_SET_BOOL(corners, sSetHidden, 1);
        ((void (*)(id, SEL, float))objc_msgSend)(corners, sSetAlpha, 0.0f);
    }
    /* iOS 6 SBSearchView sets [[_tableView layer] setCornerRadius:15.0f] in init,
     * which triggers an expensive offscreen QuartzCore corner-mask pass during
     * Spotlight swipes and leaves two floating quarter-circle corner artifacts. */
    id tv = get_ivar_id(self, "_tableView", 0);
    if (tv) {
        id tl = MSG_ID(tv, sLayer);
        if (tl) ((void (*)(id, SEL, float))objc_msgSend)(tl, sSetCR, 0.0f);
    }
    /* iOS 6 SBSearchView also places corner overlay subviews inside self / _contentView */
    id sub = MSG_ID(self, sSubviews);
    if (sub) {
        unsigned n = MSG_UINT(sub, sCount);
        for (unsigned i = 0; i < n; i++) {
            id v = MSG_ID_UINT(sub, sObjAtIdx, i);
            if (!v) continue;
            const char *cn = class_getName(object_getClass(v));
            if (cn && (strstr(cn, "Corner") != NULL || strstr(cn, "corner") != NULL)) {
                MSG_SET_BOOL(v, sSetHidden, 1);
                ((void (*)(id, SEL, float))objc_msgSend)(v, sSetAlpha, 0.0f);
            }
        }
    }
}

/* iOS 2.x / 3.x SpringBoard 3x3 Home Grid (SBIconList) & 3-Icon Dock (SBButtonBar) */
static int hook_sb3_max_cols(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 3;
}
static int hook_sb3_max_rows(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 3;
}
static float hook_sb3_horiz_inset(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 16.0f;
}
static float hook_sb3_top_pad(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 14.0f;
}
static float hook_sb3_vert_pad(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 14.0f;
}
static CGPoint hook_sb3_iconlist_origin(id self, SEL _cmd, int x, int y) {
    CGPoint pt = { 16.0f + (float)x * 74.5f, 14.0f + (float)y * 92.0f };
    if (gOrigSB3IconListOrigin && objc_getClass("SBSearchView")) {
        CGPoint orig = ((CGPoint (*)(id, SEL, int, int))gOrigSB3IconListOrigin)(self, _cmd, x, y);
        if (orig.y >= 4.0f && orig.y < 360.0f) pt.y = orig.y;
    }
    pt.x = 16.0f + (float)x * 74.5f;
    return pt;
}
static CGPoint hook_sb3_buttonbar_origin(id self, SEL _cmd, int x, int y) {
    CGPoint pt = { 16.0f + (float)x * 74.5f, 12.0f };
    if (gOrigSB3ButtonBarOrigin) {
        CGPoint orig = ((CGPoint (*)(id, SEL, int, int))gOrigSB3ButtonBarOrigin)(self, _cmd, x, y);
        if (orig.y >= 2.0f && orig.y < 40.0f) pt.y = orig.y;
    }
    int count = 3;
    SEL sVis = sel_registerName("visibleIconsInRow:");
    if (class_getInstanceMethod(object_getClass(self), sVis)) {
        int n = ((int (*)(id, SEL, int))objc_msgSend)(self, sVis, y);
        if (n >= 1 && n <= 4) count = n;
    }
    float iconW = 59.0f;
    float gap = (count > 1) ? ((gRealW - 32.0f - iconW * (float)count) / (float)(count - 1)) : 0.0f;
    if (gap < 4.0f) gap = 4.0f;
    float totalW = iconW * (float)count + gap * (float)(count - 1);
    float startX = (gRealW - totalW) * 0.5f;
    pt.x = startX + (float)x * (iconW + gap);
    return pt;
}
static BOOL hook_sb3_search_should_apps(id self, SEL _cmd) {
    id apps = get_ivar_id(self, "_matchingLaunchingIcons", 0);
    if (apps && MSG_UINT(apps, sCount) > 0) return 1;
    return gOrigSB3SearchShouldApps
        ? ((BOOL (*)(id, SEL))gOrigSB3SearchShouldApps)(self, _cmd) : 0;
}
static CGSize hook_sb3_iconlist_defsize(id self, SEL _cmd) {
    CGSize sz = { gRealW, 320.0f };
    if (gOrigSB3IconListDefSize) {
        sz = ((CGSize (*)(id, SEL))gOrigSB3IconListDefSize)(self, _cmd);
    }
    if (sz.w > gRealW + 1.0f) sz.w = gRealW;
    return sz;
}
static void fit_keyboard_view(id view);
static void hook_sb3_show_kbd(id self, SEL _cmd, BOOL show, BOOL anim) {
    if (gOrigSB3ShowKbd) ((void (*)(id, SEL, BOOL, BOOL))gOrigSB3ShowKbd)(self, _cmd, show, anim);
    id kbd = get_ivar_id(self, "_keyboard", 0);
    if (kbd && show) {
        id sup = MSG_ID(kbd, sSuperview);
        CGRect sb = sup ? msg_rect(sup, sBounds) : msg_rect(kbd, sBounds);
        fit_keyboard_view(kbd);
        if (sup) {
            float sc = gRealW / 320.0f;
            CGPoint ctr = { gRealW * 0.5f, sb.size.h - (216.0f * sc * 0.5f) };
            gInKbdFit = 1;
            MSG_SET_PT(kbd, sSetCenter, ctr);
            gInKbdFit = 0;
        }
    }
}

/* ============================================================================
 * 1c. Music.app Now Playing Screen & CoverFlow Native 240x432 Layout Fixes
 * ============================================================================ */
static CGSize hook_mp_trans_size_that_fits(id self, SEL _cmd, CGSize sz) {
    (void)self; (void)_cmd; (void)sz;
    CGSize out = { gRealW, 76.0f };
    return out;
}

static void hook_mp_volview_layout(id self, SEL _cmd) {
    if (gOrigMPVolViewLayout) {
        ((void (*)(id, SEL))gOrigMPVolViewLayout)(self, _cmd);
    }
    id sup = MSG_ID(self, sSuperview);
    if (sup) {
        CGRect sb = msg_rect(sup, sBounds);
        CGRect f = msg_rect(self, sFrame);
        if (sb.size.w >= 200.0f && sb.size.w <= 255.0f && f.size.w < sb.size.w - 40.0f && f.size.h >= 16.0f && f.size.h <= 50.0f) {
            f.origin.x = 16.0f;
            f.size.w = sb.size.w - 32.0f;
            MSG_SET_RECT(self, sSetFrame, f);
            if (gOrigMPVolViewLayout) {
                ((void (*)(id, SEL))gOrigMPVolViewLayout)(self, _cmd);
            }
        }
    }
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w < 120.0f || b.size.w > 255.0f) return;
    id subs = MSG_ID(self, sSubviews);
    unsigned int n = subs ? MSG_UINT(subs, sCount) : 0;
    id slider = NULL, routeBtn = NULL;
    for (unsigned int i = 0; i < n; i++) {
        id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!sv || n31_view_is_hidden(sv)) continue;
        const char *cn = class_getName(object_getClass(sv));
        if (!cn) continue;
        if (strstr(cn, "Slider")) slider = sv;
        else if (strstr(cn, "Button")) routeBtn = sv;
    }
    if (slider) {
        float sw = b.size.w;
        if (routeBtn) {
            CGRect rf = msg_rect(routeBtn, sFrame);
            if (rf.size.w > 4.0f && rf.size.w < 60.0f) {
                rf.origin.x = b.size.w - rf.size.w;
                MSG_SET_RECT(routeBtn, sSetFrame, rf);
                sw -= (rf.size.w + 8.0f);
            }
        }
        CGRect sf = msg_rect(slider, sFrame);
        sf.origin.x = 0.0f;
        sf.size.w = sw;
        if (sf.size.h < 20.0f) sf.size.h = b.size.h > 20.0f ? b.size.h : 24.0f;
        MSG_SET_RECT(slider, sSetFrame, sf);
    }
}

static void hook_mp_trans_layout(id self, SEL _cmd) {
    if (gOrigMPTransLayout) {
        ((void (*)(id, SEL))gOrigMPTransLayout)(self, _cmd);
    }
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w > 255.0f || b.size.w < 100.0f) return;
    float w = b.size.w, h = b.size.h;

    id bgV   = get_ivar_id(self, "_backgroundView", 0);
    id prevB = get_ivar_id(self, "_previousButton", 0);
    id playB = get_ivar_id(self, "_playButton", 0);
    id nextB = get_ivar_id(self, "_nextButton", 0);
    id volS  = get_ivar_id(self, "_volumeSlider", 0);
    id devB  = get_ivar_id(self, "_devicePickerButton", 0);

    id subs = MSG_ID(self, sSubviews);
    unsigned int n = subs ? MSG_UINT(subs, sCount) : 0;

    if (!volS) {
        for (unsigned int i = 0; i < n; i++) {
            id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (!sv || n31_view_is_hidden(sv)) continue;
            const char *cn = class_getName(object_getClass(sv));
            if (cn && (strstr(cn, "MPVolumeView") || strstr(cn, "MPVolumeSlider") || strstr(cn, "VolumeSlider"))) {
                volS = sv;
                break;
            }
        }
    }

    if (!prevB && !playB && !nextB) {
        /* iOS 5/6 IUPortraitTransportControls / MPTransportControls: collect visible transport buttons by x */
        id btns[8]; float bx[8]; unsigned int nb = 0;
        for (unsigned int i = 0; i < n && nb < 8; i++) {
            id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (!sv || sv == volS || sv == devB || n31_view_is_hidden(sv)) continue;
            const char *cn = class_getName(object_getClass(sv));
            if (cn && (strstr(cn, "TransportButton") || strstr(cn, "Button"))) {
                CGRect sf = msg_rect(sv, sFrame);
                if (sf.size.w >= 20.0f && sf.size.w <= 135.0f && sf.origin.y < h * 0.65f) {
                    btns[nb] = sv; bx[nb] = sf.origin.x; nb++;
                }
            }
        }
        /* Insertion sort left-to-right */
        for (unsigned int i = 1; i < nb; i++) {
            id tb = btns[i]; float tx = bx[i]; unsigned int j = i;
            while (j > 0 && bx[j - 1] > tx) { btns[j] = btns[j - 1]; bx[j] = bx[j - 1]; j--; }
            btns[j] = tb; bx[j] = tx;
        }
        if (nb == 3) { prevB = btns[0]; playB = btns[1]; nextB = btns[2]; }
    }

    if (bgV) {
        CGRect f = { { 0.0f, 0.0f }, { w, h } };
        MSG_SET_RECT(bgV, sSetFrame, f);
    }
    /* Fit all 3 transport buttons cleanly inside 240px (max width w/3 = 80px, never clipping Next!) */
    float maxBtnW = (float)((int)(w / 3.0f));
    if (playB) {
        CGRect f = msg_rect(playB, sFrame);
        if (f.size.w > maxBtnW) f.size.w = maxBtnW;
        f.origin.x = (float)((int)((w - f.size.w) * 0.5f));
        if (f.origin.y > 14.0f) f.origin.y = 6.0f;
        MSG_SET_RECT(playB, sSetFrame, f);
    }
    if (prevB) {
        CGRect f = msg_rect(prevB, sFrame);
        if (f.size.w > maxBtnW) f.size.w = maxBtnW;
        f.origin.x = (float)((int)(w * 0.17f - f.size.w * 0.5f));
        if (f.origin.x < 0.0f) f.origin.x = 0.0f;
        if (f.origin.y > 14.0f) f.origin.y = 6.0f;
        MSG_SET_RECT(prevB, sSetFrame, f);
    }
    if (nextB) {
        CGRect f = msg_rect(nextB, sFrame);
        if (f.size.w > maxBtnW) f.size.w = maxBtnW;
        f.origin.x = (float)((int)(w * 0.83f - f.size.w * 0.5f));
        if (f.origin.x + f.size.w > w) f.origin.x = w - f.size.w;
        if (f.origin.y > 14.0f) f.origin.y = 6.0f;
        MSG_SET_RECT(nextB, sSetFrame, f);
    }
    float volW = w - 32.0f;
    if (devB && !n31_view_is_hidden(devB)) {
        CGRect df = msg_rect(devB, sFrame);
        if (df.size.w > 4.0f && df.size.w < 60.0f) {
            df.origin.x = w - df.size.w - 10.0f;
            df.origin.y = h - df.size.h - 6.0f;
            MSG_SET_RECT(devB, sSetFrame, df);
            volW -= (df.size.w + 8.0f);
        }
    }
    if (volS) {
        CGRect vf = msg_rect(volS, sFrame);
        vf.origin.x = 16.0f;
        if (h >= 60.0f) vf.origin.y = h - 30.0f;
        vf.size.w = volW;
        if (vf.size.h < 22.0f) vf.size.h = 24.0f;
        MSG_SET_RECT(volS, sSetFrame, vf);
    }
}

static void adjust_np_portrait_vc(id vc) {
    if (!vc) return;
    id view = MSG_ID(vc, sel_registerName("view"));
    id trans = get_ivar_id(vc, "_transportControls", 0xa0);
    if (view && trans) {
        CGRect vb = msg_rect(view, sBounds);
        if (vb.size.w <= 255.0f && vb.size.h > 200.0f) {
            CGRect tf = { { 0.0f, vb.size.h - 76.0f }, { vb.size.w, 76.0f } };
            MSG_SET_RECT(trans, sSetFrame, tf);
        }
    }
}

static void hook_mp_marquee_noop_bool(id self, SEL _cmd, BOOL flag) {
    (void)self; (void)_cmd; (void)flag;
}
static void hook_mp_marquee_noop(id self, SEL _cmd) {
    (void)self; (void)_cmd;
}

static void hook_np_portrait_load(id self, SEL _cmd) {
    if (gOrigNPPortraitLoad) ((void (*)(id, SEL))gOrigNPPortraitLoad)(self, _cmd);
    adjust_np_portrait_vc(self);
}

static void hook_np_portrait_appear(id self, SEL _cmd, BOOL anim) {
    if (gOrigNPPortraitAppear) ((void (*)(id, SEL, BOOL))gOrigNPPortraitAppear)(self, _cmd, anim);
    adjust_np_portrait_vc(self);
}

static void adjust_np_album_vc(id vc) {
    if (!vc) return;
    id view = MSG_ID(vc, sel_registerName("view"));
    id art  = get_ivar_id(vc, "_artworkView", 0xa0);
    if (view && art) {
        CGRect vb = msg_rect(view, sBounds);
        if (vb.size.w <= 255.0f && vb.size.h > 200.0f) {
            /* Available space between 64px top bar and 76px compact transport bar = 292px ->
             * full uncropped 240x240 album artwork centered cleanly! */
            float topY = 64.0f;
            float availH = vb.size.h - topY - 76.0f;
            if (availH < 200.0f) { topY = 0.0f; availH = vb.size.h - 76.0f; }
            CGRect af = { { 0.0f, topY }, { vb.size.w, availH } };
            MSG_SET_RECT(art, sSetFrame, af);
            MSG_SET_INT(art, sSetContentMode, 1 /* UIViewContentModeScaleAspectFit */);
        }
    }
}

static void hook_np_album_load(id self, SEL _cmd) {
    if (gOrigNPAlbumLoad) ((void (*)(id, SEL))gOrigNPAlbumLoad)(self, _cmd);
    adjust_np_album_vc(self);
}

static void hook_np_album_appear(id self, SEL _cmd, BOOL anim) {
    if (gOrigNPAlbumAppear) ((void (*)(id, SEL, BOOL))gOrigNPAlbumAppear)(self, _cmd, anim);
    adjust_np_album_vc(self);
}

/* Music.app CoverFlow: UICoverFlowLayer hardcodes 320x480 / 480x320 geometry ->
 * keep layer bounds at 320x480, center at (120, 216), and scale uniformly 0.75x! */
static id hook_coverflow_init(id self, SEL _cmd, CGRect f, id delegate) {
    id res = gOrigCoverFlowInit
             ? ((id (*)(id, SEL, CGRect, id))gOrigCoverFlowInit)(self, _cmd, f, delegate)
             : self;
    if (res && gScaleWindowMode == N31_SCALE_NATIVE) {
        id cfLayer = get_ivar_id(res, "_coverFlowLayer", 0x30);
        if (cfLayer) {
            float sc = gRealW / 320.0f; /* 0.75 */
            CGRect lb = { { 0.0f, 0.0f }, { 320.0f, 480.0f } };
            CGPoint lp = { gRealW * 0.5f, gRealH * 0.5f };
            CATransform3D t3d = { {
                sc,   0.0f, 0.0f, 0.0f,
                0.0f, sc,   0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f,
                0.0f, 0.0f, 0.0f, 1.0f
            } };
            MSG_SET_RECT(cfLayer, sSetBounds, lb);
            MSG_SET_PT(cfLayer, sel_registerName("setPosition:"), lp);
            ((void (*)(id, SEL, CATransform3D))objc_msgSend)(cfLayer, sSetTransform, t3d);
        }
    }
    return res;
}

static CGPoint hook_coverflow_pt(id self, SEL _cmd, id touch) {
    CGPoint pt = { 0.0f, 0.0f };
    if (gOrigCoverFlowPt) {
        pt = ((CGPoint (*)(id, SEL, id))gOrigCoverFlowPt)(self, _cmd, touch);
    }
    if (gScaleWindowMode == N31_SCALE_NATIVE) {
        float sc = gRealW / 320.0f; /* 0.75 */
        pt.x = 160.0f + (pt.x - gRealW * 0.5f) / sc;
        pt.y = 240.0f + (pt.y - gRealH * 0.5f) / sc;
    }
    return pt;
}

/* PhotoLibrary Wallpaper Picker: fill 240x432 vertically (zoomToFillScale = 0.90x) -> ZERO black top bar! */
static float hook_pl_tile_def_zoom(id self, SEL _cmd) {
    if (MSG_BOOL(self, sel_registerName("_clientIsWallpaper"))) {
        float z = MSG_FLT(self, sel_registerName("zoomToFillScale"));
        if (z > 0.1f) return z;
    }
    return gOrigPLTileDefZoom ? ((float (*)(id, SEL))gOrigPLTileDefZoom)(self, _cmd) : 1.0f;
}

static float hook_pl_tile_min_zoom(id self, SEL _cmd) {
    if (MSG_BOOL(self, sel_registerName("_clientIsWallpaper"))) {
        float z = MSG_FLT(self, sel_registerName("zoomToFillScale"));
        if (z > 0.1f) return z;
    }
    return gOrigPLTileMinZoom ? ((float (*)(id, SEL))gOrigPLTileMinZoom)(self, _cmd) : 1.0f;
}

static void hook_pl_tile_adj_voff(id self, SEL _cmd) {
    if (MSG_BOOL(self, sel_registerName("_clientIsWallpaper"))) {
        return; /* Never shift wallpaper down into a black top gap */
    }
    if (gOrigPLTileAdjVOff) ((void (*)(id, SEL))gOrigPLTileAdjVOff)(self, _cmd);
}

/* ============================================================================
 * 2. Lock Screen & Power-Off Slider (fit 320px bars cleanly inside 240x432)
 *    - Lock Screen "slide to unlock" (SBAwayLockBar / bottom TPBottomLockBar) -> bottom
 *    - Power Down "slide to power off" (TPBottomLockBar in SBPowerDownView)   -> TOP!
 *    - Power Down "Cancel" bar (TPBottomButtonBar in SBPowerDownView)         -> bottom
 * ============================================================================ */
static IMP gOrigTPBtnBarLayout = NULL;
static IMP gOrigSBPowerDownLayout = NULL;
static IMP gOrigActionSliderLayout = NULL;
static IMP gOrigCCContentLayout = NULL;
static IMP gOrigCCUIContainerLayout = NULL;
static IMP gOrigAlertCtrlViewLayout = NULL;
static IMP gOrigInputSetLayout = NULL;
static IMP gOrigInputSetSetFrame = NULL;
static IMP gOrigInputSetSetCenter = NULL;
static IMP gOrigTPLockSetTransform = NULL;
static IMP gOrigTPLockSetFrame = NULL;
static IMP gOrigTPLockDidMoveToWin = NULL;
static IMP gOrigTPLockAdjustKnob = NULL;
static IMP gOrigTPKnobSetFrame = NULL;
static IMP gOrigTPKnobSetCenter = NULL;
static IMP gOrigTPKnobMouseUp = NULL;
static IMP gOrigTPKnobTouchesEnded = NULL;
static IMP gOrigSBFDateLayout = NULL;
static int gInLockBarFit = 0;

/* iPhone OS 1-3 TPLockKnobView drag completion helper: when TPBottomLockBar / TPTopLockBar
 * is scaled 0.75x (320 -> 240px), mouseUp:/touchesEnded: compares knob right-edge against
 * unscaled/scaled bar width mismatch and snaps back instead of unlocking / powering down.
 * If the user slid the knob past ~55% of the track (x >= 125px), cleanly complete unlock! */
static void n31_knob_maybe_complete_unlock(id knob, float pre_x) {
    if (!knob || !gNativeMode || pre_x < 125.0f) return;
    id bar = get_ivar_id(knob, "_track", 0);
    if (!bar) {
        id sup = MSG_ID(knob, sSuperview);
        while (sup && !is_kind_of(sup, "TPBottomLockBar"))
            sup = MSG_ID(sup, sSuperview);
        bar = sup;
    }
    if (!bar || !is_kind_of(bar, "TPBottomLockBar")) return;
    SEL sUnlock = sel_registerName("unlock");
    if (MSG_BOOL1(bar, sel_registerName("respondsToSelector:"), (id)sUnlock)) {
        MSG_VOID(bar, sUnlock);
    }
}

static void hook_tp_knob_mouse_up(id self, SEL _cmd, void *ev) {
    float pre_x = msg_rect(self, sFrame).origin.x;
    if (gOrigTPKnobMouseUp)
        ((void (*)(id, SEL, void *))gOrigTPKnobMouseUp)(self, _cmd, ev);
    if (pre_x >= 125.0f && msg_rect(self, sFrame).origin.x < 120.0f) {
        /* Original mouseUp snapped the knob back instead of unlocking! */
        n31_knob_maybe_complete_unlock(self, pre_x);
    }
}

static void hook_tp_knob_touches_ended(id self, SEL _cmd, id touches, id ev) {
    float pre_x = msg_rect(self, sFrame).origin.x;
    if (gOrigTPKnobTouchesEnded)
        ((void (*)(id, SEL, id, id))gOrigTPKnobTouchesEnded)(self, _cmd, touches, ev);
    if (pre_x >= 125.0f && msg_rect(self, sFrame).origin.x < 120.0f) {
        n31_knob_maybe_complete_unlock(self, pre_x);
    }
}

static void hook_tp_knob_set_frame(id self, SEL _cmd, CGRect f) {
    id sup = MSG_ID(self, sSuperview);
    if (sup && is_kind_of(sup, "TPBottomLockBar") && f.size.h >= 30.0f && f.size.h <= 64.0f) {
        CGRect sb = msg_rect(sup, sBounds);
        if (sb.size.h >= 80.0f && sb.size.h <= 112.0f)
            f.origin.y = (sb.size.h - f.size.h) * 0.5f;
    }
    if (gOrigTPKnobSetFrame)
        ((void (*)(id, SEL, CGRect))gOrigTPKnobSetFrame)(self, _cmd, f);
}

static void hook_tp_knob_set_center(id self, SEL _cmd, CGPoint c) {
    id sup = MSG_ID(self, sSuperview);
    if (sup && is_kind_of(sup, "TPBottomLockBar")) {
        CGRect sb = msg_rect(sup, sBounds);
        if (sb.size.h >= 80.0f && sb.size.h <= 112.0f)
            c.y = sb.size.h * 0.5f;
    }
    if (gOrigTPKnobSetCenter)
        ((void (*)(id, SEL, CGPoint))gOrigTPKnobSetCenter)(self, _cmd, c);
}

static void hook_sbf_date_layout(id self, SEL _cmd) {
    static int in_dt = 0;
    if (gOrigSBFDateLayout) ((void (*)(id, SEL))gOrigSBFDateLayout)(self, _cmd);
    if (!self || in_dt) return;
    id sup = MSG_ID(self, sSuperview);
    if (!sup) return;
    CGRect sb = msg_rect(sup, sBounds);
    CGRect b = msg_rect(self, sBounds);
    /* iOS 7-10 SBFLockScreenDateView: "Wednesday, November 25" clips left/right on 240px width;
     * apply a clean 0.80x scale centered horizontally so clock + full date have crisp margins. */
    if (sb.size.w >= 220.0f && sb.size.w <= 260.0f && b.size.w >= 200.0f && b.size.h >= 40.0f) {
        in_dt = 1;
        float sc = 0.80f;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = msg_point(self, sCenter);
        ctr.x = sb.size.w * 0.5f;
        MSG_SET_PT(self, sSetCenter, ctr);
        in_dt = 0;
    }
}

static int lock_ref_ok(id cand, float vh) {
    if (!cand) return 0;
    CGRect rb = msg_rect(cand, sBounds);
    return (rb.size.h >= 20.0f && rb.size.h < vh - 8.0f);
}

static void center_lock_knob(id view, float vh) {
    SEL sKnob = sel_registerName("knob");
    SEL sWell = sel_registerName("well");
    SEL sLbl  = sel_registerName("labelView");
    SEL sResp = sel_registerName("respondsToSelector:");
    id knob = MSG_BOOL1(view, sResp, (id)sKnob) ? MSG_ID(view, sKnob) : NULL;
    if (!knob) knob = get_ivar_id(view, "_knobView", 0);
    if (!knob) return;

    id ref = NULL;
    id c = MSG_BOOL1(view, sResp, (id)sWell) ? MSG_ID(view, sWell) : NULL;
    if (lock_ref_ok(c, vh)) ref = c;
    if (!ref && lock_ref_ok((c = get_ivar_id(view, "_wellView", 0)), vh)) ref = c;
    if (!ref && lock_ref_ok((c = get_ivar_id(view, "_track", 0)), vh)) ref = c;
    if (!ref && MSG_BOOL1(view, sResp, (id)sLbl) && lock_ref_ok((c = MSG_ID(view, sLbl)), vh)) ref = c;
    if (!ref && lock_ref_ok((c = get_ivar_id(view, "_labelView", 0)), vh)) ref = c;
    if (!ref) {
        /* When the dark track is drawn directly in the 96px bar (iOS 4.2.1 SBAwayLockBar),
         * Apple's _adjustKnobOrigin reads self.frame.size.height (72px after 0.75x scale!)
         * instead of self.bounds.size.height (96px), shifting the knob 12px high (y=36 vs 48).
         * Center the knob at view's own bounds midpoint (vh * 0.5) in ksup coordinates! */
        ref = view;
    }
    CGRect rb = msg_rect(ref, sBounds);
    id ksup = MSG_ID(knob, sSuperview);
    if (!ksup) return;
    CGPoint rmid = { rb.size.w * 0.5f, rb.size.h * 0.5f };
    CGPoint pt;
    /* ARM32 APCS: 8-byte CGPoint return MUST use objc_msgSend_stret! */
    ((void (*)(CGPoint *, id, SEL, CGPoint, id))objc_msgSend_stret)(
        &pt, ksup, sel_registerName("convertPoint:fromView:"), rmid, ref);
    CGPoint kc = msg_point(knob, sCenter);
    float dy = kc.y - pt.y;
    if (dy < -1.0f || dy > 1.0f) {
        kc.y = pt.y;
        MSG_SET_PT(knob, sSetCenter, kc);
    }
}

static void fit_lock_bar(id view) {
    if (!view || gInLockBarFit) return;
    CGRect b = msg_rect(view, sBounds);
    if (b.size.w >= 220.0f && b.size.w <= 340.0f && b.size.h >= 40.0f && b.size.h <= 120.0f) {
        gInLockBarFit = 1;
        id sup = MSG_ID(view, sSuperview);
        CGPoint cur_ctr = msg_point(view, sCenter);
        float vw = (b.size.w < 300.0f) ? 320.0f : b.size.w;
        float vh = b.size.h;
        float sc = gRealW / vw; /* 240 / 320 = 0.75 */
        if (b.size.w < 300.0f) {
            CGRect nb = { { 0.0f, 0.0f }, { vw, vh } };
            MSG_SET_RECT(view, sSetBounds, nb);
        }
        center_lock_knob(view, vh);
        MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
        if (sup) {
            CGRect sb = msg_rect(sup, sBounds);
            id sup2 = MSG_ID(sup, sSuperview);
            int is_power_down = is_kind_of(view, "TPTopLockBar") ||
                                is_kind_of(sup, "SBPowerDownView") ||
                                (sup2 && is_kind_of(sup2, "SBPowerDownView")) ||
                                (!is_kind_of(view, "SBAwayLockBar") && cur_ctr.y < sb.size.h * 0.45f);
            float cy = is_power_down
                ? (20.0f + vh * sc * 0.5f)
                : (sb.size.h - vh * sc * 0.5f);
            CGPoint ctr = { sb.size.w * 0.5f, cy };
            MSG_SET_PT(view, sSetCenter, ctr);
        }
        gInLockBarFit = 0;
    }
}

static void hook_tp_lock_set_transform(id self, SEL _cmd, CGAffineTransform t) {
    if (!gInLockBarFit) {
        /* SpringBoard resets SBAwayLockBar/TPBottomLockBar transform to Identity (or pure
         * translation during slide-in/out animations) after layoutSubviews; keep the 0.75x
         * horizontal/vertical fit locked while preserving any slide translation (tx, ty)! */
        CGRect b = msg_rect(self, sBounds);
        if (b.size.w >= 290.0f && b.size.w <= 340.0f) {
            float sc = gRealW / b.size.w; /* 0.75 */
            float mag = t.a * t.a + t.b * t.b;
            if (mag > (sc + 0.05f) * (sc + 0.05f)) {
                t.a *= sc; t.b *= sc;
                t.c *= sc; t.d *= sc;
            }
        }
    }
    if (gOrigTPLockSetTransform)
        ((void (*)(id, SEL, CGAffineTransform))gOrigTPLockSetTransform)(self, _cmd, t);
}

static void hook_tp_lock_set_frame(id self, SEL _cmd, CGRect f) {
    if (gOrigTPLockSetFrame)
        ((void (*)(id, SEL, CGRect))gOrigTPLockSetFrame)(self, _cmd, f);
    if (!gInLockBarFit)
        fit_lock_bar(self);
}

static void hook_tp_lock_did_move_to_win(id self, SEL _cmd) {
    if (gOrigTPLockDidMoveToWin)
        ((void (*)(id, SEL))gOrigTPLockDidMoveToWin)(self, _cmd);
    fit_lock_bar(self);
}

static void hook_tp_lock_adjust_knob(id self, SEL _cmd) {
    if (gOrigTPLockAdjustKnob)
        ((void (*)(id, SEL))gOrigTPLockAdjustKnob)(self, _cmd);
    CGRect b = msg_rect(self, sBounds);
    if (b.size.h >= 40.0f && b.size.h <= 120.0f)
        center_lock_knob(self, b.size.h);
}

static void fit_powerdown_cancel_bar(id view) {
    static int in_cb = 0;
    if (!view || in_cb) return;
    id sup = MSG_ID(view, sSuperview);
    if (!sup || !is_kind_of(sup, "SBPowerDownView")) return;
    CGRect b = msg_rect(view, sBounds);
    if (b.size.w >= 220.0f && b.size.w <= 340.0f && b.size.h >= 40.0f && b.size.h <= 140.0f) {
        in_cb = 1;
        float vw = (b.size.w < 300.0f) ? 320.0f : b.size.w;
        float vh = b.size.h;
        float sc = gRealW / vw;
        if (b.size.w < 300.0f) {
            CGRect nb = { { 0.0f, 0.0f }, { vw, vh } };
            MSG_SET_RECT(view, sSetBounds, nb);
        }
        /* Expand Cancel button symmetrically to fill the 320px well on every layout pass
         * (prevents left-aligned 200px Cancel button inside 320px dark track on iOS 3-6). */
        id subs = MSG_ID(view, sSubviews);
        if (subs) {
            unsigned int n = MSG_UINT(subs, sCount);
            for (unsigned int i = 0; i < n; i++) {
                id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
                if (!sv) continue;
                if (is_kind_of(sv, "UIButton") || is_kind_of(sv, "TPPushButton")) {
                    CGRect sf = msg_rect(sv, sFrame);
                    if (sf.size.w >= 120.0f && sf.size.w < vw - 50.0f) {
                        sf.origin.x = 22.0f;
                        sf.size.w = vw - 44.0f;
                        MSG_SET_RECT(sv, sSetFrame, sf);
                    }
                }
            }
        }
        MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
        CGRect sb = msg_rect(sup, sBounds);
        CGPoint ctr = { sb.size.w * 0.5f, sb.size.h - vh * sc * 0.5f };
        MSG_SET_PT(view, sSetCenter, ctr);
        in_cb = 0;
    }
}

static void hook_tp_btnbar_layout(id self, SEL _cmd) {
    if (gOrigTPBtnBarLayout) ((void (*)(id, SEL))gOrigTPBtnBarLayout)(self, _cmd);
    fit_powerdown_cancel_bar(self);
}

static inline int n31_is_240w_mode(void);

static void fit_action_slider(id view) {
    static int in_as = 0;
    if (!n31_is_240w_mode() || !view || in_as) return;
    CGRect b = msg_rect(view, sBounds);
    if (b.size.w > 232.0f && b.size.w <= 420.0f && b.size.h >= 24.0f) {
        in_as = 1;
        float sc = (gRealW - 12.0f) / b.size.w;
        if (sc < 0.60f) sc = 0.60f;
        if (sc > 1.0f) sc = 1.0f;
        MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
        id sup = MSG_ID(view, sSuperview);
        if (sup) {
            CGRect sb = msg_rect(sup, sBounds);
            CGPoint ctr = msg_point(view, sCenter);
            if (sb.size.w > 100.0f) {
                ctr.x = sb.size.w * 0.5f;
                MSG_SET_PT(view, sSetCenter, ctr);
            }
        }
        in_as = 0;
    }
}

static void hook_action_slider_layout(id self, SEL _cmd) {
    if (gOrigActionSliderLayout) ((void (*)(id, SEL))gOrigActionSliderLayout)(self, _cmd);
    fit_action_slider(self);
}

static void fit_cc_content_view(id view) {
    static int in_cc = 0;
    if (!n31_is_240w_mode() || !view || in_cc) return;
    CGRect b = msg_rect(view, sBounds);
    if (b.size.w > 246.0f && b.size.w <= 420.0f && b.size.h >= 60.0f) {
        in_cc = 1;
        float sc = gRealW / b.size.w;
        if (sc < 0.60f) sc = 0.60f;
        if (sc > 1.0f) sc = 1.0f;
        MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
        id sup = MSG_ID(view, sSuperview);
        if (sup) {
            CGRect sb = msg_rect(sup, sBounds);
            if (sb.size.w > 100.0f && sb.size.h > 60.0f) {
                CGPoint ctr = { sb.size.w * 0.5f, sb.size.h - (b.size.h * sc * 0.5f) };
                MSG_SET_PT(view, sSetCenter, ctr);
            }
        }
        in_cc = 0;
    }
}

static void hook_cc_content_layout(id self, SEL _cmd) {
    if (gOrigCCContentLayout) ((void (*)(id, SEL))gOrigCCContentLayout)(self, _cmd);
    fit_cc_content_view(self);
}

static void hook_ccui_container_layout(id self, SEL _cmd) {
    if (gOrigCCUIContainerLayout) ((void (*)(id, SEL))gOrigCCUIContainerLayout)(self, _cmd);
    fit_cc_content_view(self);
}

/* iOS 8-10 _UIAlertControllerView (alerts = 270px, action sheets = 304px): scale cleanly inside 240px */
static void hook_alert_ctrl_view_layout(id self, SEL _cmd) {
    static int in_ac = 0;
    if (gOrigAlertCtrlViewLayout) ((void (*)(id, SEL))gOrigAlertCtrlViewLayout)(self, _cmd);
    if (!n31_is_240w_mode() || !self || in_ac) return;
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w > 236.0f && b.size.w <= 420.0f && b.size.h >= 40.0f) {
        in_ac = 1;
        float sc = (gRealW - 10.0f) / b.size.w;
        if (sc < 0.65f) sc = 0.65f;
        if (sc > 1.0f) sc = 1.0f;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        id sup = MSG_ID(self, sSuperview);
        if (sup) {
            CGRect sb = msg_rect(sup, sBounds);
            if (sb.size.w > 100.0f) {
                CGPoint ctr = msg_point(self, sCenter);
                ctr.x = sb.size.w * 0.5f;
                MSG_SET_PT(self, sSetCenter, ctr);
            }
        }
        in_ac = 0;
    }
}

static void hook_sb_powerdown_layout(id self, SEL _cmd) {
    if (gOrigSBPowerDownLayout) ((void (*)(id, SEL))gOrigSBPowerDownLayout)(self, _cmd);
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned int n = MSG_UINT(subs, sCount);
    for (unsigned int i = 0; i < n; i++) {
        id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!sv) continue;
        if (is_kind_of(sv, "TPBottomLockBar"))
            fit_lock_bar(sv);
        else if (is_kind_of(sv, "TPBottomButtonBar") || is_kind_of(sv, "TPBottomSingleButtonBar"))
            fit_powerdown_cancel_bar(sv);
        else if (is_kind_of(sv, "_UIActionSlider"))
            fit_action_slider(sv);
    }
}

static void fit_lock_top(id view) {
    CGRect b = msg_rect(view, sBounds);
    if (b.size.w > 245.0f) {
        float sc = gRealW / b.size.w;
        MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = { gRealW * 0.5f, 20.0f + (b.size.h * sc * 0.5f) };
        MSG_SET_PT(view, sSetCenter, ctr);
    }
}

static void hook_away_lock_layout(id self, SEL _cmd) {
    if (gOrigAwayLockLayout) ((void (*)(id, SEL))gOrigAwayLockLayout)(self, _cmd);
    fit_lock_bar(self);
}

static void hook_tp_lock_layout(id self, SEL _cmd) {
    if (gOrigTPLockLayout) ((void (*)(id, SEL))gOrigTPLockLayout)(self, _cmd);
    fit_lock_bar(self);
}

static void hook_away_date_layout(id self, SEL _cmd) {
    if (gOrigAwayDateLayout) ((void (*)(id, SEL))gOrigAwayDateLayout)(self, _cmd);
    fit_lock_top(self);
}

static void hook_tp_lcd_layout(id self, SEL _cmd) {
    if (gOrigTPLCDLayout) ((void (*)(id, SEL))gOrigTPLCDLayout)(self, _cmd);
    /* Only scale top lock-screen LCD clock/date views (>250px wide) */
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w > 250.0f) {
        float sc = gRealW / b.size.w;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = { gRealW * 0.5f, b.size.h * sc * 0.5f };
        MSG_SET_PT(self, sSetCenter, ctr);
    }
}

/* ============================================================================
 * 3. On-Screen Keyboard (320x216 -> 0.75x GPU transform = exact 240x162!)
 *    - Standard apps (Notes, Safari, Mail, Settings): scale UIPeripheralHostView
 *      ONLY (always resetting child UIKeyboard transform to Identity -> zero
 *      double-scaling!).
 *    - SpringBoard Spotlight (SBKeyboard inside SBSearchView._contentView):
 *      scale SBKeyboard directly and anchor flush at Y=270..432 over the Dock!
 * ============================================================================ */
static inline int n31_is_240w_mode(void) {
    return (gScaleWindowMode == N31_SCALE_NATIVE || gScaleWindowMode == N31_SCALE_COMPAT);
}

/* Check whether an ancestor is already a 0.75x-scaled passcode container so
 * keyboards embedded inside passcode views are never double-scaled! */
static int n31_inside_scaled_passcode_view(id view) {
    id p = view ? MSG_ID(view, sSuperview) : NULL;
    for (int d = 0; d < 6 && p; d++) {
        if (is_kind_of(p, "SBUIPasscodeLockViewBase") ||
            is_kind_of(p, "DevicePINPane"))
            return 1;
        p = MSG_ID(p, sSuperview);
    }
    return 0;
}

static int gInPasscodeFit = 0;
static IMP gOrigSBDevLockLayout = NULL;
static IMP gOrigSBUIPasscodeLayout = NULL;
static IMP gOrigDevicePINLayout = NULL;
static IMP gOrigTPPhonePadLayout = NULL;

/* iOS 4/5/6 SBDeviceLockView: keep container at NATIVE 240x432 so _titleView and
 * _entryView span the full 240 px width cleanly (never shrunk to 180 px on the left!),
 * and scale ONLY oversized (>250 px) keypad subviews (SBDeviceLockKeypad / TPPhonePad)
 * to 0.75x flush at the bottom! Embedded UIKeyboard is already scaled by fit_keyboard_view. */
static void fit_sb_devlock_view(id view) {
    if (!n31_is_240w_mode() || !view || gInPasscodeFit) return;
    gInPasscodeFit = 1;
    CGRect vb = msg_rect(view, sBounds);
    id subs = MSG_ID(view, sSubviews);
    if (subs) {
        unsigned int n = MSG_UINT(subs, sCount);
        for (unsigned int i = 0; i < n; i++) {
            id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (!sv) continue;
            if (is_kind_of(sv, "UIKeyboard") || is_kind_of(sv, "UIPeripheralHostView"))
                continue;
            CGRect sb = msg_rect(sv, sBounds);
            if (is_kind_of(sv, "SBDeviceLockKeypad") || is_kind_of(sv, "TPPhonePad") ||
                (sb.size.w >= 300.0f && sb.size.w <= 340.0f && sb.size.h >= 150.0f && sb.size.h <= 260.0f)) {
                float sc = gRealW / (sb.size.w > 1.0f ? sb.size.w : 320.0f);
                MSG_SET_XFORM(sv, sSetTransform, make_scale(sc, sc));
                CGPoint ctr = { gRealW * 0.5f, vb.size.h - (sb.size.h * sc * 0.5f) };
                MSG_SET_PT(sv, sSetCenter, ctr);
            } else if (sb.size.w > gRealW + 4.0f && sb.size.h < 140.0f) {
                /* Title/entry header wider than 240 px: clamp to native 240 px */
                CGRect f = msg_rect(sv, sFrame);
                f.origin.x = 0.0f;
                f.size.w = gRealW;
                MSG_SET_RECT(sv, sSetFrame, f);
            }
        }
    }
    gInPasscodeFit = 0;
}

static void fit_passcode_container(id view) {
    if (!n31_is_240w_mode() || !view || gInPasscodeFit) return;
    id sup = MSG_ID(view, sSuperview);
    if (!sup) return;
    CGRect sb = msg_rect(sup, sBounds);
    if (sb.size.w < 200.0f || sb.size.w > 260.0f || sb.size.h < 200.0f) return;

    gInPasscodeFit = 1;
    float sc = sb.size.w / 320.0f; /* 240 / 320 = 0.75 */
    float target_h = sb.size.h / sc; /* e.g. 432 / 0.75 = 576 (or 412 / 0.75 = 549) */
    CGRect b = msg_rect(view, sBounds);
    BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                   ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);

    if (b.size.w < 318.0f || b.size.w > 322.0f ||
        b.size.h < target_h - 2.0f || b.size.h > target_h + 2.0f) {
        CGRect nb = { { 0.0f, 0.0f }, { 320.0f, target_h } };
        MSG_SET_RECT(view, sSetBounds, nb);
    }
    MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));
    CGPoint ctr = { sb.size.w * 0.5f, sb.size.h * 0.5f };
    MSG_SET_PT(view, sSetCenter, ctr);

    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
    gInPasscodeFit = 0;
}

static void hook_sbdevlock_layout(id self, SEL _cmd) {
    if (gOrigSBDevLockLayout) ((void (*)(id, SEL))gOrigSBDevLockLayout)(self, _cmd);
    fit_sb_devlock_view(self);
}

static void hook_sbuipasscode_layout(id self, SEL _cmd) {
    fit_passcode_container(self);
    if (gOrigSBUIPasscodeLayout) ((void (*)(id, SEL))gOrigSBUIPasscodeLayout)(self, _cmd);
    fit_passcode_container(self);
}

static void hook_devicepin_layout(id self, SEL _cmd) {
    fit_passcode_container(self);
    if (gOrigDevicePINLayout) ((void (*)(id, SEL))gOrigDevicePINLayout)(self, _cmd);
    fit_passcode_container(self);
}

/* iOS 1/2/3 Lock Screen Passcode Keypad (SBPasscodeKeypad / TPPhonePad) & standalone
 * 320px dialer keypads: scale to 0.75x centered flush at bottom inside 240px superview.
 * Skips when inside SBDeviceLockView, SBUIPasscodeLockViewBase, or DevicePINPane (already scaled). */
static void hook_tp_phonepad_layout(id self, SEL _cmd) {
    if (gOrigTPPhonePadLayout) ((void (*)(id, SEL))gOrigTPPhonePadLayout)(self, _cmd);
    if (!n31_is_240w_mode() || !self || gInPasscodeFit || n31_inside_scaled_passcode_view(self))
        return;
    id sup = MSG_ID(self, sSuperview);
    if (!sup || is_kind_of(sup, "SBDeviceLockView")) return;
    CGRect sb = msg_rect(sup, sBounds);
    CGRect b  = msg_rect(self, sBounds);
    if (sb.size.w >= 200.0f && sb.size.w <= 260.0f && sb.size.h >= 160.0f &&
        b.size.w >= 300.0f && b.size.w <= 340.0f && b.size.h >= 150.0f && b.size.h <= 260.0f) {
        gInPasscodeFit = 1;
        float sc = gRealW / b.size.w;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = { sb.size.w * 0.5f, sb.size.h - (b.size.h * sc * 0.5f) };
        MSG_SET_PT(self, sSetCenter, ctr);
        gInPasscodeFit = 0;
    }
}

static IMP gOrigPeriphSetTransform = NULL;
static IMP gOrigInputSetSetTransform = NULL;

static void fit_keyboard_view(id view) {
    if (!n31_is_240w_mode() || !view || gInKbdFit || n31_inside_scaled_passcode_view(view)) return;
    id sup = MSG_ID(view, sSuperview);
    CGRect sb = sup ? msg_rect(sup, sBounds) : (CGRect){ {0.0f, 0.0f}, {gRealW, gRealH} };
    float availW = (sb.size.w > 100.0f) ? sb.size.w : gRealW;
    int isLandscape = (availW >= 360.0f) ? 1 : 0;

    CGRect b = msg_rect(view, sBounds);
    int matchPortrait  = (!isLandscape && b.size.w >= 200.0f && b.size.w <= 340.0f && b.size.h >= 110.0f && b.size.h <= 280.0f);
    int matchLandscape = (isLandscape  && b.size.w >= 340.0f && b.size.w <= 520.0f && b.size.h >= 110.0f && b.size.h <= 260.0f);
    if (!matchPortrait && !matchLandscape) return;

    gInKbdFit = 1;
    float vw = isLandscape ? ((b.size.w < 460.0f) ? 480.0f : b.size.w)
                           : ((b.size.w < 300.0f) ? 320.0f : b.size.w);
    float vh = isLandscape ? ((b.size.h < 150.0f) ? 162.0f : b.size.h)
                           : ((b.size.h < 200.0f) ? 216.0f : b.size.h);
    float sc = availW / vw; /* Portrait: 240/320 = 0.75; Landscape: 432/480 = 0.90 */
    if (sc > 1.0f) sc = 1.0f;
    CGRect cur_f = msg_rect(view, sFrame);

    /* Snap bounds & scale with UIView animations DISABLED so UIKit's keyboard
     * slide-up / rotation block never creates an unwanted scale jump! */
    BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                   ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);

    if (b.size.w < vw - 1.0f || b.size.h < vh - 1.0f) {
        CGRect nb = { { 0.0f, 0.0f }, { vw, vh } };
        MSG_SET_RECT(view, sSetBounds, nb);
        b = nb;
    }
    /* Ensure child UIKeyboard / UIKeyboardImpl is unscaled Identity + full virtual bounds */
    CGAffineTransform idt = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
    id subs = MSG_ID(view, sSubviews);
    if (subs) {
        unsigned int n = MSG_UINT(subs, sCount);
        for (unsigned int i = 0; i < n; i++) {
            id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (sv && (is_kind_of(sv, "UIKeyboard") || is_kind_of(sv, "UIKeyboardImpl"))) {
                MSG_SET_XFORM(sv, sSetTransform, idt);
                CGRect svb = msg_rect(sv, sBounds);
                if (svb.size.w < vw - 1.0f || svb.size.h < vh - 1.0f) {
                    CGRect svf = { { 0.0f, 0.0f }, { vw, vh } };
                    MSG_SET_RECT(sv, sSetFrame, svf);
                }
            }
        }
    }
    MSG_SET_XFORM(view, sSetTransform, make_scale(sc, sc));

    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);

    if (sup && sb.size.h > 100.0f) {
        /* Only pin onscreen keyboards to bottom; leave dismissed keyboards below sb.size.h */
        if (cur_f.origin.y < sb.size.h - 20.0f) {
            CGPoint ctr = { availW * 0.5f, sb.size.h - (vh * sc * 0.5f) };
            MSG_SET_PT(view, sSetCenter, ctr);
        } else {
            CGPoint ctr = msg_point(view, sCenter);
            if (ctr.x != availW * 0.5f) {
                if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);
                ctr.x = availW * 0.5f;
                MSG_SET_PT(view, sSetCenter, ctr);
                if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
            }
        }
    }
    gInKbdFit = 0;
}

static void apply_kbd_setframe_no_scale_anim(id self, SEL _cmd, CGRect f, IMP orig) {
    if (!n31_is_240w_mode()) {
        if (orig) ((void (*)(id, SEL, CGRect))orig)(self, _cmd, f);
        return;
    }
    BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                   ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
    CGPoint old_ctr = msg_point(self, sCenter);
    id sup = MSG_ID(self, sSuperview);
    CGRect sb = sup ? msg_rect(sup, sBounds) : (CGRect){ {0.0f, 0.0f}, {gRealW, gRealH} };
    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);
    gInKbdFit = 1;
    CGAffineTransform idt = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
    MSG_SET_XFORM(self, sSetTransform, idt);
    gInKbdFit = 0;
    if (orig) ((void (*)(id, SEL, CGRect))orig)(self, _cmd, f);
    fit_keyboard_view(self);
    if (wasAnim) {
        CGPoint new_ctr = msg_point(self, sCenter);
        /* Keep horizontal center locked to new_ctr.x so keyboard NEVER slides diagonally
         * from right-up (160, 324) to left-down (120, 351)! If appearing onscreen from an
         * unscaled initial frame (old_ctr.y above new_ctr.y), start smoothly below bottom edge. */
        CGRect nf = msg_rect(self, sFrame);
        if (old_ctr.y < new_ctr.y && new_ctr.y < sb.size.h) {
            old_ctr.y = sb.size.h + nf.size.h * 0.5f;
        }
        old_ctr.x = new_ctr.x;
        MSG_SET_PT(self, sSetCenter, old_ctr);
        MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
        MSG_SET_PT(self, sSetCenter, new_ctr);
    }
}

static void apply_kbd_setcenter_clean(id self, SEL _cmd, CGPoint c, IMP orig) {
    if (!n31_is_240w_mode() || gInKbdFit || n31_inside_scaled_passcode_view(self)) {
        if (orig) ((void (*)(id, SEL, CGPoint))orig)(self, _cmd, c);
        return;
    }
    id sup = MSG_ID(self, sSuperview);
    CGRect sb = sup ? msg_rect(sup, sBounds) : (CGRect){ {0.0f, 0.0f}, {gRealW, gRealH} };
    float availW = (sb.size.w > 100.0f) ? sb.size.w : gRealW;
    float availH = (sb.size.h > 100.0f) ? sb.size.h : gRealH;
    int isLandscape = (availW >= 360.0f) ? 1 : 0;
    CGRect b = msg_rect(self, sBounds);
    int matchP = (!isLandscape && b.size.w >= 200.0f && b.size.w <= 340.0f && b.size.h >= 110.0f && b.size.h <= 280.0f);
    int matchL = (isLandscape  && b.size.w >= 340.0f && b.size.w <= 520.0f && b.size.h >= 110.0f && b.size.h <= 260.0f);
    if (matchP || matchL) {
        float vw = isLandscape ? ((b.size.w < 460.0f) ? 480.0f : b.size.w)
                               : ((b.size.w < 300.0f) ? 320.0f : b.size.w);
        float vh = isLandscape ? ((b.size.h < 150.0f) ? 162.0f : b.size.h)
                               : ((b.size.h < 200.0f) ? 216.0f : b.size.h);
        float sc = availW / vw;
        if (sc > 1.0f) sc = 1.0f;
        /* Snap bounds & scale with animations OFF before animating center straight vertically */
        BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                       ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
        if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);
        gInKbdFit = 1;
        if (b.size.w < vw - 1.0f || b.size.h < vh - 1.0f) {
            CGRect nb = { { 0.0f, 0.0f }, { vw, vh } };
            MSG_SET_RECT(self, sSetBounds, nb);
        }
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        /* Pre-align current center.x so start of animation is straight below target */
        CGPoint cur = msg_point(self, sCenter);
        if (cur.x != availW * 0.5f) {
            cur.x = availW * 0.5f;
            if (orig) ((void (*)(id, SEL, CGPoint))orig)(self, _cmd, cur);
        }
        gInKbdFit = 0;
        if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
        /* Adjust target center directly into scaled coordinates BEFORE calling orig */
        c.x = availW * 0.5f;
        if (c.y < availH) {
            c.y = availH - (vh * sc * 0.5f);
        } else {
            c.y = availH + (vh * sc * 0.5f);
        }
        if (orig) ((void (*)(id, SEL, CGPoint))orig)(self, _cmd, c);
        return;
    }
    if (orig) ((void (*)(id, SEL, CGPoint))orig)(self, _cmd, c);
    fit_keyboard_view(self);
}

static void hook_periph_layout(id self, SEL _cmd) {
    if (gOrigPeriphLayout) ((void (*)(id, SEL))gOrigPeriphLayout)(self, _cmd);
    fit_keyboard_view(self);
}

static void hook_periph_setframe(id self, SEL _cmd, CGRect f) {
    apply_kbd_setframe_no_scale_anim(self, _cmd, f, gOrigPeriphSetFrame);
}

static void hook_periph_setcenter(id self, SEL _cmd, CGPoint c) {
    apply_kbd_setcenter_clean(self, _cmd, c, gOrigPeriphSetCenter);
}

static void hook_inputset_layout(id self, SEL _cmd) {
    if (gOrigInputSetLayout) ((void (*)(id, SEL))gOrigInputSetLayout)(self, _cmd);
    fit_keyboard_view(self);
}

static void hook_inputset_setframe(id self, SEL _cmd, CGRect f) {
    apply_kbd_setframe_no_scale_anim(self, _cmd, f, gOrigInputSetSetFrame);
}

static void hook_inputset_setcenter(id self, SEL _cmd, CGPoint c) {
    apply_kbd_setcenter_clean(self, _cmd, c, gOrigInputSetSetCenter);
}

static void hook_kbd_layout(id self, SEL _cmd) {
    if (gOrigKbdLayout) ((void (*)(id, SEL))gOrigKbdLayout)(self, _cmd);
    if (is_kind_of(self, "SBKeyboard")) {
        fit_keyboard_view(self);
        return;
    }
    id sup = MSG_ID(self, sSuperview);
    if (sup && (is_kind_of(sup, "UIPeripheralHostView") || is_kind_of(sup, "UIInputSetHostView"))) {
        fit_keyboard_view(sup);
    } else if (!objc_getClass("UIPeripheralHostView")) {
        /* iOS 2.x / 3.x: UIKeyboard is direct (no UIPeripheralHostView wrapper) */
        fit_keyboard_view(self);
    }
}

static void hook_kbd_setframe(id self, SEL _cmd, CGRect f) {
    apply_kbd_setframe_no_scale_anim(self, _cmd, f, gOrigKbdSetFrame);
}

static void hook_kbd_setcenter(id self, SEL _cmd, CGPoint c) {
    apply_kbd_setcenter_clean(self, _cmd, c, gOrigKbdSetCenter);
}

static CGAffineTransform scale_kbd_transform(id self, CGAffineTransform t) {
    if (!n31_is_240w_mode() || gInKbdFit || n31_inside_scaled_passcode_view(self)) return t;
    id sup = MSG_ID(self, sSuperview);
    CGRect sb = sup ? msg_rect(sup, sBounds) : (CGRect){ {0.0f, 0.0f}, {gRealW, gRealH} };
    float availW = (sb.size.w > 100.0f) ? sb.size.w : gRealW;
    int isLandscape = (availW >= 360.0f) ? 1 : 0;
    CGRect b = msg_rect(self, sBounds);
    int matchP = (!isLandscape && b.size.w >= 200.0f && b.size.w <= 340.0f && b.size.h >= 110.0f && b.size.h <= 280.0f);
    int matchL = (isLandscape  && b.size.w >= 340.0f && b.size.w <= 520.0f && b.size.h >= 110.0f && b.size.h <= 260.0f);
    if (matchP || matchL) {
        float vw = isLandscape ? ((b.size.w < 460.0f) ? 480.0f : b.size.w)
                               : ((b.size.w < 300.0f) ? 320.0f : b.size.w);
        float sc = availW / vw;
        if (sc > 1.0f) sc = 1.0f;
        float mag = t.a * t.a + t.b * t.b;
        if (mag > (sc + 0.04f) * (sc + 0.04f)) {
            t.a *= sc; t.b *= sc; t.c *= sc; t.d *= sc;
            t.tx *= sc; t.ty *= sc;
        }
    }
    return t;
}

static void hook_periph_settransform(id self, SEL _cmd, CGAffineTransform t) {
    t = scale_kbd_transform(self, t);
    if (gOrigPeriphSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigPeriphSetTransform)(self, _cmd, t);
}

static void hook_inputset_settransform(id self, SEL _cmd, CGAffineTransform t) {
    t = scale_kbd_transform(self, t);
    if (gOrigInputSetSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigInputSetSetTransform)(self, _cmd, t);
}

static void hook_kbd_settransform(id self, SEL _cmd, CGAffineTransform t) {
    t = scale_kbd_transform(self, t);
    if (gOrigKbdSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigKbdSetTransform)(self, _cmd, t);
}

static void hook_sbkbd_settransform(id self, SEL _cmd, CGAffineTransform t) {
    t = scale_kbd_transform(self, t);
    if (gOrigSBKbdSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigSBKbdSetTransform)(self, _cmd, t);
}

static void hook_sbkbd_layout(id self, SEL _cmd) {
    if (gOrigSBKbdLayout) ((void (*)(id, SEL))gOrigSBKbdLayout)(self, _cmd);
    fit_keyboard_view(self);
}

static void hook_sbkbd_setframe(id self, SEL _cmd, CGRect f) {
    apply_kbd_setframe_no_scale_anim(self, _cmd, f, gOrigSBKbdSetFrame);
}

static void hook_sbkbd_setcenter(id self, SEL _cmd, CGPoint c) {
    if (gOrigSBKbdSetCenter) ((void (*)(id, SEL, CGPoint))gOrigSBKbdSetCenter)(self, _cmd, c);
    fit_keyboard_view(self);
}

/* Pressed-key popup preview (UIKBKeyView added directly to untransformed UITextEffectsWindow):
 * UIKeyboardLayoutStar converts its local rect to window space (0.75x size) and creates UIKBKeyView
 * with that shrunken frame, while UIKeyboardCache draws the artwork at 1.0x -> cropping 25%!
 * Init at full 1.0x unclipped bounds and apply 0.75x transform centered on the converted frame! */
static id hook_kb_keyview_init(id self, SEL _cmd, CGRect f, id kbd, id key, int state) {
    if (n31_is_240w_mode() &&
        (state == 1 || state == 4 || state == 8 || state == 16) &&
        f.size.w > 1.0f && f.size.h > 50.0f) {
        float sc = gRealW / 320.0f; /* 0.75 */
        CGPoint ctr = { f.origin.x + f.size.w * 0.5f, f.origin.y + f.size.h * 0.5f };
        CGRect full = { { 0.0f, 0.0f }, { f.size.w / sc, f.size.h / sc } };
        id res = gOrigKBKeyViewInit
                 ? ((id (*)(id, SEL, CGRect, id, id, int))gOrigKBKeyViewInit)(self, _cmd, full, kbd, key, state)
                 : self;
        if (res) {
            BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                           ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
            if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);
            MSG_SET_RECT(res, sSetBounds, full);
            MSG_SET_PT(res, sSetCenter, ctr);
            MSG_SET_XFORM(res, sSetTransform, make_scale(sc, sc));
            if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
        }
        return res;
    }
    return gOrigKBKeyViewInit
           ? ((id (*)(id, SEL, CGRect, id, id, int))gOrigKBKeyViewInit)(self, _cmd, f, kbd, key, state)
           : self;
}

/* iOS 2.2.1 pressed-key popup preview (UIKeyboardLayoutRoman m_activeKeyView / m_accentedKeyView):
 * activateCompositeKey: converts the popup's origin from 320x216 keyboard space into UITextEffectsWindow
 * space (0.75x) via convertPoint:toView:, but keeps the popup's size unscaled (1.0x) and adds it directly
 * to the untransformed window!
 * IMPORTANT: On iOS 2.2.1 QuartzCore (CA_ENABLE_OGL=1), applying a scale CGAffineTransform to the popup
 * breaks masksToBounds/glScissor clipping on its letter-atlas subview (exposing the whole QAZ/WSX sheet!).
 * Instead, scale pv's frame size and (once per cached view, guarded by tag) its descendant frames by 0.75x
 * while keeping transform = Identity so QuartzCore clipping stays 100% intact! */
#define N31_KB_ROMAN_SCALED_TAG 0x31324B42

static void scale_view_tree_frames(id view, float sc) {
    id subs = MSG_ID(view, sSubviews);
    if (!subs) return;
    SEL sLayer = sel_registerName("layer");
    SEL sSetContentsRect = sel_registerName("setContentsRect:");
    SEL sClips = sel_registerName("clipsToBounds");
    unsigned int n = MSG_UINT(subs, sCount);
    for (unsigned int i = 0; i < n; i++) {
        id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!sv) continue;
        CGRect f = msg_rect(sv, sFrame);
        CGRect nf = { { f.origin.x * sc, f.origin.y * sc },
                      { f.size.w * sc, f.size.h * sc } };
        /* iOS 2.2.1 UIKeyboardLayoutRoman places the huge letter-atlas UIImageView at (-ox, -oy)
         * inside a clipsToBounds=YES container view (sv). When scaled to 0.75x, convert that
         * atlas child to exact CALayer.contentsRect UV cropping so ONLY the single active key glyph
         * is drawn (zero atlas overflow on both MBX hardware and NanoEmu)! */
        if (MSG_BOOL(sv, sClips)) {
            id csubs = MSG_ID(sv, sSubviews);
            if (csubs && MSG_UINT(csubs, sCount) == 1) {
                id child = MSG_ID_UINT(csubs, sObjAtIdx, 0);
                if (child) {
                    CGRect cf = msg_rect(child, sFrame);
                    if (cf.size.w > f.size.w + 4.0f || cf.size.h > f.size.h + 4.0f) {
                        id layer = MSG_ID(child, sLayer);
                        if (layer && cf.size.w > 1.0f && cf.size.h > 1.0f) {
                            CGRect crect = {
                                { -cf.origin.x / cf.size.w, -cf.origin.y / cf.size.h },
                                { f.size.w / cf.size.w,     f.size.h / cf.size.h }
                            };
                            CGRect child_nf = { { 0.0f, 0.0f }, { nf.size.w, nf.size.h } };
                            MSG_SET_RECT(sv, sSetFrame, nf);
                            MSG_SET_RECT(child, sSetFrame, child_nf);
                            MSG_SET_RECT(layer, sSetContentsRect, crect);
                            continue;
                        }
                    }
                }
            }
        }
        MSG_SET_RECT(sv, sSetFrame, nf);
        scale_view_tree_frames(sv, sc);
    }
}

static void scale_roman_popup_view(id self, const char *ivar) {
    if (!n31_is_240w_mode()) return;
    id pv = get_ivar_id(self, ivar, 0);
    if (!pv) return;
    id sup = MSG_ID(pv, sSuperview);
    if (!sup || is_kind_of(sup, "UIKeyboardSublayout") || is_kind_of(sup, "UIKeyboardLayout") ||
        is_kind_of(sup, "UIKeyboard") || is_kind_of(sup, "UIKeyboardImpl"))
        return;
    CGRect f = msg_rect(pv, sFrame);
    if (f.size.w < 10.0f || f.size.h < 10.0f) return;
    float sc = gRealW / 320.0f; /* 0.75 */
    BOOL wasAnim = (gClsUIView && sAreAnimationsEnabled && sSetAnimationsEnabled)
                   ? MSG_BOOL((id)gClsUIView, sAreAnimationsEnabled) : 0;
    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 0);
    SEL sTag = sel_registerName("tag");
    SEL sSetTag = sel_registerName("setTag:");
    int already = (MSG_INT(pv, sTag) == N31_KB_ROMAN_SCALED_TAG);
    /* Always shrink pv.frame.size because activateCompositeKey: resets frame to full 1.0x size
     * at the converted 0.75x window origin on every tap; only shrink subviews once per cached view. */
    CGRect nf = { { f.origin.x, f.origin.y }, { f.size.w * sc, f.size.h * sc } };
    MSG_SET_RECT(pv, sSetFrame, nf);
    if (!already) {
        scale_view_tree_frames(pv, sc);
        MSG_SET_INT(pv, sSetTag, N31_KB_ROMAN_SCALED_TAG);
    }
    if (wasAnim) MSG_SET_BOOL((id)gClsUIView, sSetAnimationsEnabled, 1);
}

static void hook_kb_roman_activate(id self, SEL _cmd, id key) {
    if (gOrigKBRomanActivate) ((void (*)(id, SEL, id))gOrigKBRomanActivate)(self, _cmd, key);
    scale_roman_popup_view(self, "m_activeKeyView");
}

static void hook_kb_roman_show_variants(id self, SEL _cmd, id key) {
    if (gOrigKBRomanShowVariants) ((void (*)(id, SEL, id))gOrigKBRomanShowVariants)(self, _cmd, key);
    scale_roman_popup_view(self, "m_accentedKeyView");
}

static void hook_kb_roman_deactivate(id self, SEL _cmd) {
    if (gOrigKBRomanDeactivate) ((void (*)(id, SEL))gOrigKBRomanDeactivate)(self, _cmd);
}

/* ============================================================================
 * 4. Dialogs & Pickers (UIAlertView, UIModalView/WebUIModalAlertSheet, UIActionSheet, UIPickerView)
 *    On iOS 4.2.1, UIAlertView and UIModalView are independent sibling subclasses of UIView
 *    and both run a 3-stage bounce animation ending in _popoutAnimationDidStop:finished:
 *    resetting transform to Identity. Scaling inside setTransform: + re-applying on layout
 *    and popout-stop fits ALL alerts cleanly to 224px (8px margins on both sides)!
 * ============================================================================ */
static CGAffineTransform clamp_popup_xform(id view, CGAffineTransform t, float max_w) {
    if (!n31_is_240w_mode()) return t;
    CGRect b = msg_rect(view, sBounds);
    /* Handle both upright (a,d != 0) and 90-deg rotated landscape alerts (b,c != 0).
     * Strictly idempotent: check current transform magnitude so [super setTransform:]
     * (UIAlertView -> UIModalView) or bounce-animation reuse NEVER double-scales alerts! */
    float ab = (t.b < 0.0f) ? -t.b : t.b;
    float ac = (t.c < 0.0f) ? -t.c : t.c;
    if (ab > 0.35f || ac > 0.35f) {
        /* Rotated 90 deg: bounds.height maps to physical X (240px), bounds.width maps to physical Y (432px) */
        float sc_x = (b.size.h > max_w) ? (max_w / b.size.h) : 1.0f;
        float sc_y = (b.size.w > gRealH - 24.0f) ? ((gRealH - 24.0f) / b.size.w) : 1.0f;
        float sc = (sc_x < sc_y) ? sc_x : sc_y;
        float mag2 = t.b * t.b + t.c * t.c; /* 2 * scale^2 for 90-deg rot; each leg has scale^2 */
        float leg2 = (ab > ac) ? (t.b * t.b) : (t.c * t.c);
        (void)mag2;
        if (sc < 0.999f && leg2 > (sc + 0.02f) * (sc + 0.02f)) {
            t.a *= sc; t.b *= sc; t.c *= sc; t.d *= sc;
        }
        return t;
    }
    if (b.size.w > 236.0f) {
        float sc = max_w / b.size.w;
        float mag2 = t.a * t.a + t.b * t.b;
        /* Only scale down if current magnitude exceeds target sc (prevents 0.78*0.78 double scaling!) */
        if (mag2 > (sc + 0.02f) * (sc + 0.02f)) {
            t.a *= sc; t.b *= sc; t.c *= sc; t.d *= sc;
        }
    }
    return t;
}

static CGPoint clamp_alert_center(id self, CGPoint ctr) {
    if (!n31_is_240w_mode() || !self) return ctr;
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w > 236.0f || b.size.h > 236.0f) {
        id sup = MSG_ID(self, sSuperview);
        if (sup) {
            CGRect sb = msg_rect(sup, sBounds);
            float visW = (sb.size.w > gRealW + 4.0f) ? gRealW : sb.size.w;
            ctr.x = visW * 0.5f;
            if (sb.size.h > gRealH + 4.0f && gScaleWindowMode == N31_SCALE_NATIVE) {
                ctr.y = gRealH * 0.5f;
            }
        } else if (ctr.x > gRealW * 0.5f + 4.0f) {
            ctr.x = gRealW * 0.5f;
        }
    }
    return ctr;
}

static void ensure_alert_scaled(id self) {
    static int in_alert = 0;
    if (!n31_is_240w_mode() || !self || in_alert) return;
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w > 236.0f || b.size.h > 236.0f) {
        in_alert = 1;
        /* Preserve 90-degree rotation if alert is rotated for landscape; otherwise reset to Identity
         * (which hook_*_set_transform scales cleanly via clamp_popup_xform). */
        SEL sXform = sel_registerName("transform");
        CGAffineTransform cur = msg_xform(self, sXform);
        float ab = (cur.b < 0.0f) ? -cur.b : cur.b;
        float ac = (cur.c < 0.0f) ? -cur.c : cur.c;
        if (ab > 0.1f || ac > 0.1f) {
            CGAffineTransform rot = { 0.0f, (cur.b >= 0.0f) ? 1.0f : -1.0f,
                                      (cur.c >= 0.0f) ? 1.0f : -1.0f, 0.0f, 0.0f, 0.0f };
            MSG_SET_XFORM(self, sSetTransform, rot);
        } else {
            CGAffineTransform idt = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
            MSG_SET_XFORM(self, sSetTransform, idt);
        }
        CGPoint ctr = clamp_alert_center(self, msg_point(self, sCenter));
        MSG_SET_PT(self, sSetCenter, ctr);
        in_alert = 0;
    }
}

static void hook_alert_set_transform(id self, SEL _cmd, CGAffineTransform t) {
    CGAffineTransform nt = clamp_popup_xform(self, t, gRealW - 16.0f);
    if (gOrigAlertSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigAlertSetTransform)(self, _cmd, nt);
}
static void hook_alert_set_center(id self, SEL _cmd, CGPoint c) {
    c = clamp_alert_center(self, c);
    if (gOrigAlertSetCenter) ((void (*)(id, SEL, CGPoint))gOrigAlertSetCenter)(self, _cmd, c);
}
static void hook_alert_layout(id self, SEL _cmd) {
    if (gOrigAlertLayout) ((void (*)(id, SEL))gOrigAlertLayout)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_alert_layout_method(id self, SEL _cmd) {
    if (gOrigAlertLayoutMethod) ((void (*)(id, SEL))gOrigAlertLayoutMethod)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_alert_layout_anim(id self, SEL _cmd, BOOL animated) {
    if (gOrigAlertLayoutAnim) ((void (*)(id, SEL, BOOL))gOrigAlertLayoutAnim)(self, _cmd, animated);
    ensure_alert_scaled(self);
}
static void hook_alert_layout_popup(id self, SEL _cmd, int orient, BOOL animated) {
    if (gOrigAlertLayoutPopup) ((void (*)(id, SEL, int, BOOL))gOrigAlertLayoutPopup)(self, _cmd, orient, animated);
    ensure_alert_scaled(self);
}
static void hook_alert_did_move_to_win(id self, SEL _cmd) {
    if (gOrigAlertDidMoveToWin) ((void (*)(id, SEL))gOrigAlertDidMoveToWin)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_alert_popout_did_stop(id self, SEL _cmd, id anim, id fin) {
    if (gOrigAlertPopoutDidStop) ((void (*)(id, SEL, id, id))gOrigAlertPopoutDidStop)(self, _cmd, anim, fin);
    ensure_alert_scaled(self);
}

static void hook_modal_set_transform(id self, SEL _cmd, CGAffineTransform t) {
    CGAffineTransform nt = clamp_popup_xform(self, t, gRealW - 16.0f);
    if (gOrigModalSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigModalSetTransform)(self, _cmd, nt);
}
static void hook_modal_set_center(id self, SEL _cmd, CGPoint c) {
    c = clamp_alert_center(self, c);
    if (gOrigModalSetCenter) ((void (*)(id, SEL, CGPoint))gOrigModalSetCenter)(self, _cmd, c);
}
static void hook_modal_layout(id self, SEL _cmd) {
    if (gOrigModalLayout) ((void (*)(id, SEL))gOrigModalLayout)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_modal_layout_method(id self, SEL _cmd) {
    if (gOrigModalLayoutMethod) ((void (*)(id, SEL))gOrigModalLayoutMethod)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_modal_layout_anim(id self, SEL _cmd, BOOL animated) {
    if (gOrigModalLayoutAnim) ((void (*)(id, SEL, BOOL))gOrigModalLayoutAnim)(self, _cmd, animated);
    ensure_alert_scaled(self);
}
static void hook_modal_layout_popup(id self, SEL _cmd, int orient, BOOL animated) {
    if (gOrigModalLayoutPopup) ((void (*)(id, SEL, int, BOOL))gOrigModalLayoutPopup)(self, _cmd, orient, animated);
    ensure_alert_scaled(self);
}
static void hook_modal_did_move_to_win(id self, SEL _cmd) {
    if (gOrigModalDidMoveToWin) ((void (*)(id, SEL))gOrigModalDidMoveToWin)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_modal_popout_did_stop(id self, SEL _cmd, id anim, id fin) {
    if (gOrigModalPopoutDidStop) ((void (*)(id, SEL, id, id))gOrigModalPopoutDidStop)(self, _cmd, anim, fin);
    ensure_alert_scaled(self);
}

static void hook_alert_win_set_frame(id self, SEL _cmd, CGRect f) {
    if (gScaleWindowMode == N31_SCALE_NATIVE && f.size.w > gRealW + 4.0f) {
        f.origin.x = 0.0f; f.origin.y = 0.0f;
        f.size.w = gRealW; f.size.h = gRealH;
    }
    if (gOrigAlertWinSetFrame) ((void (*)(id, SEL, CGRect))gOrigAlertWinSetFrame)(self, _cmd, f);
}

static void hook_alert_win_make_key(id self, SEL _cmd) {
    if (gScaleWindowMode == N31_SCALE_NATIVE) {
        CGRect f = msg_rect(self, sFrame);
        if (f.size.w > gRealW + 4.0f) {
            CGRect nf = { { 0.0f, 0.0f }, { gRealW, gRealH } };
            MSG_SET_RECT(self, sSetFrame, nf);
        }
    }
    if (gOrigAlertWinMakeKey) ((void (*)(id, SEL))gOrigAlertWinMakeKey)(self, _cmd);
}

static void hook_sb_nowplaying_sheet_layout(id self, SEL _cmd) {
    if (gOrigSBNowPlayingSheetLayout) ((void (*)(id, SEL))gOrigSBNowPlayingSheetLayout)(self, _cmd);
    ensure_alert_scaled(self);
}
static void hook_sb_nowplaying_sheet_set_transform(id self, SEL _cmd, CGAffineTransform t) {
    CGAffineTransform nt = clamp_popup_xform(self, t, gRealW - 16.0f);
    if (gOrigSBNowPlayingSheetSetTransform)
        ((void (*)(id, SEL, CGAffineTransform))gOrigSBNowPlayingSheetSetTransform)(self, _cmd, nt);
}
static void hook_sb_nowplaying_sheet_set_center(id self, SEL _cmd, CGPoint c) {
    c = clamp_alert_center(self, c);
    if (gOrigSBNowPlayingSheetSetCenter)
        ((void (*)(id, SEL, CGPoint))gOrigSBNowPlayingSheetSetCenter)(self, _cmd, c);
}

static void hook_sb_set_backlight_level(id self, SEL _cmd, float level) {
    if (gOrigSBSetBacklightLevel)
        ((void (*)(id, SEL, float))gOrigSBSetBacklightLevel)(self, _cmd, level);
    if (level >= 0.0f && level <= 1.0f) {
        n31_hw_set_backlight(level);
    }
}

static void hook_prefs_set_backlight_val(id self, SEL _cmd, id val, id spec) {
    if (gOrigPrefsSetBacklightVal)
        ((void (*)(id, SEL, id, id))gOrigPrefsSetBacklightVal)(self, _cmd, val, spec);
    if (val) {
        SEL sF = sel_registerName("floatValue");
        if (MSG_BOOL1(val, sel_registerName("respondsToSelector:"), (id)sF)) {
            float f = MSG_FLT(val, sF);
            if (f >= 0.0f && f <= 1.0f) {
                n31_hw_set_backlight(f);
            }
        }
    }
}

static void hook_sheet_set_transform(id self, SEL _cmd, CGAffineTransform t) {
    CGAffineTransform nt = clamp_popup_xform(self, t, gRealW);
    if (gOrigSheetSetTransform) ((void (*)(id, SEL, CGAffineTransform))gOrigSheetSetTransform)(self, _cmd, nt);
}

static void hook_sheet_layout(id self, SEL _cmd) {
    if (gOrigSheetLayout) ((void (*)(id, SEL))gOrigSheetLayout)(self, _cmd);
    if (gScaleWindowMode == 0) {
        CGRect b = msg_rect(self, sBounds);
        if (b.size.w > gRealW) {
            CGAffineTransform idt = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
            MSG_SET_XFORM(self, sSetTransform, idt);
        }
    }
}

static IMP gOrigDatePickerInit = NULL;
static IMP gOrigDatePickerLayout = NULL;
static int n31_in_picker_layout = 0;

static void n31_scale_picker_view(id self, IMP origLayout, SEL _cmd) {
    if (gScaleWindowMode != 0 || n31_in_picker_layout || !n31_is_240w_mode()) return;
    /* Do not double-scale UIDatePickerView when its parent UIDatePicker is already scaled */
    id sup = MSG_ID(self, sSuperview);
    if (sup && is_kind_of(sup, "UIDatePicker")) return;
    CGRect b = msg_rect(self, sBounds);
    CGRect f = msg_rect(self, sFrame);
    if (b.size.w >= 230.0f && b.size.w <= 340.0f && b.size.h >= 140.0f && b.size.h <= 240.0f) {
        n31_in_picker_layout = 1;
        float vw = (b.size.w < 316.0f) ? 320.0f : b.size.w;
        float vh = b.size.h;
        float sc = gRealW / vw; /* 240 / 320 = 0.75 */
        if (sc > 1.0f) sc = 1.0f;
        if (b.size.w < vw - 1.0f) {
            CGRect nb = { { 0.0f, 0.0f }, { vw, vh } };
            MSG_SET_RECT(self, sSetBounds, nb);
            if (origLayout) ((void (*)(id, SEL))origLayout)(self, _cmd);
        }
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = msg_point(self, sCenter);
        float topY = f.origin.y;
        ctr.x = gRealW * 0.5f;
        if (topY >= -2.0f && topY < 40.0f) {
            ctr.y = topY + (vh * sc * 0.5f);
        }
        MSG_SET_PT(self, sSetCenter, ctr);
        n31_in_picker_layout = 0;
    }
}

static id hook_datepicker_init(id self, SEL _cmd, CGRect f) {
    if (gScaleWindowMode == 0 && n31_is_240w_mode() && f.size.w >= 230.0f && f.size.w < 318.0f) {
        f.size.w = 320.0f;
    }
    id res = gOrigDatePickerInit ? ((id (*)(id, SEL, CGRect))gOrigDatePickerInit)(self, _cmd, f) : self;
    if (res && gScaleWindowMode == 0 && n31_is_240w_mode()) {
        n31_scale_picker_view(res, NULL, _cmd);
    }
    return res;
}

static void hook_datepicker_layout(id self, SEL _cmd) {
    if (gOrigDatePickerLayout) ((void (*)(id, SEL))gOrigDatePickerLayout)(self, _cmd);
    n31_scale_picker_view(self, gOrigDatePickerLayout, _cmd);
}

static void hook_picker_layout(id self, SEL _cmd) {
    if (gOrigPickerLayout) ((void (*)(id, SEL))gOrigPickerLayout)(self, _cmd);
    n31_scale_picker_view(self, gOrigPickerLayout, _cmd);
}

/* ============================================================================
 * 4b. Stock App Native 240x432 Layout Polish (Clock, Photos, Calendar, Notes,
 *     Voice Memos, and Launch Image Scaling for FIT / FILL / STRETCH modes)
 * ============================================================================ */

/* --- Voice Memos (iOS 3-6): CALayer.setMask: triggers an offscreen MBX FBO pass
 *     (vumask.png on the VU meter container) that blanks all earlier layers! --- */
static IMP n31_orig_layer_set_mask = NULL;
static void n31_hook_vm_layer_set_mask(id self, SEL _cmd, id mask) {
    (void)self; (void)_cmd; (void)mask;
    /* No-op in Voice Memos on iOS 3-6; clipsToBounds handles VU meter clipping cleanly */
}

/* --- Launch Image Scaling in SpringBoard for FIT / FILL / STRETCH apps --- */
static int classify_bundle_id(const char *bid);
static struct { void *img; int mode; } n31_launch_img_ring[8];
static unsigned n31_launch_img_wr = 0;
static IMP n31_orig_sbapp_defimg1 = NULL;
static IMP n31_orig_sbapp_defimg2 = NULL;
static IMP n31_orig_sb_imgv_setimg = NULL;
static IMP n31_orig_sb_imgv_layout = NULL;

static void n31_record_launch_img(id sbApp, id img) {
    if (!sbApp || !img) return;
    SEL sBid = sel_registerName("bundleIdentifier");
    if (!MSG_BOOL1(sbApp, sel_registerName("respondsToSelector:"), (id)sBid))
        sBid = sel_registerName("displayIdentifier");
    if (!MSG_BOOL1(sbApp, sel_registerName("respondsToSelector:"), (id)sBid)) return;
    id bidObj = MSG_ID(sbApp, sBid);
    if (!bidObj) return;
    const char *bid = MSG_CSTR(bidObj, sel_registerName("UTF8String"));
    if (!bid || !bid[0]) return;
    int mode = classify_bundle_id(bid);
    if (mode == N31_SCALE_FIT || mode == N31_SCALE_FILL || mode == N31_SCALE_STRETCH) {
        n31_launch_img_ring[n31_launch_img_wr & 7u].img = (void *)img;
        n31_launch_img_ring[n31_launch_img_wr & 7u].mode = mode;
        n31_launch_img_wr++;
    }
}

static int n31_lookup_launch_img_mode(id img) {
    if (!img) return 0;
    for (int i = 0; i < 8; i++) {
        if (n31_launch_img_ring[i].img == (void *)img)
            return n31_launch_img_ring[i].mode;
    }
    return 0;
}

static id n31_hook_sbapp_defimg1(id self, SEL _cmd, void *a) {
    id img = n31_orig_sbapp_defimg1 ? ((id (*)(id, SEL, void *))n31_orig_sbapp_defimg1)(self, _cmd, a) : NULL;
    n31_record_launch_img(self, img);
    return img;
}

static id n31_hook_sbapp_defimg2(id self, SEL _cmd, void *a, void *b) {
    id img = n31_orig_sbapp_defimg2 ? ((id (*)(id, SEL, void *, void *))n31_orig_sbapp_defimg2)(self, _cmd, a, b) : NULL;
    n31_record_launch_img(self, img);
    return img;
}

static void n31_apply_launch_img_mode(id imgView) {
    if (!imgView) return;
    id img = MSG_ID(imgView, sel_registerName("image"));
    int mode = n31_lookup_launch_img_mode(img);
    if (mode != N31_SCALE_FIT && mode != N31_SCALE_FILL && mode != N31_SCALE_STRETCH)
        return;
    /* Map N31 mode -> UIViewContentMode: FIT=1 (AspectFit), FILL=2 (AspectFill), STRETCH=0 (ScaleToFill) */
    int cm = (mode == N31_SCALE_FIT) ? 1 : (mode == N31_SCALE_FILL ? 2 : 0);
    ((void (*)(id, SEL, int))objc_msgSend)(imgView, sel_registerName("setContentMode:"), cm);
    MSG_SET_BOOL(imgView, sel_registerName("setClipsToBounds:"), 1);
    CGRect f = msg_rect(imgView, sFrame);
    if (f.size.w > gRealW + 1.0f || f.size.h > gRealH + 1.0f) {
        float y0 = (f.origin.y >= 18.0f && f.origin.y <= 24.0f) ? f.origin.y : 0.0f;
        CGRect nf = { { 0.0f, y0 }, { gRealW, gRealH - y0 } };
        MSG_SET_RECT(imgView, sSetFrame, nf);
    }
}

static void n31_hook_sb_imgv_setimg(id self, SEL _cmd, id img) {
    if (n31_orig_sb_imgv_setimg) ((void (*)(id, SEL, id))n31_orig_sb_imgv_setimg)(self, _cmd, img);
    n31_apply_launch_img_mode(self);
}

static void n31_hook_sb_imgv_layout(id self, SEL _cmd) {
    if (n31_orig_sb_imgv_layout) ((void (*)(id, SEL))n31_orig_sb_imgv_layout)(self, _cmd);
    n31_apply_launch_img_mode(self);
}

/* --- Notes (iOS 2-6): Torn-paper / bottom-bar left margin alignment + 4-button bottom bar --- */
static IMP n31_orig_notes_bg_layout = NULL;
static IMP n31_orig_notes_nav_layout = NULL;

static void n31_hook_notes_bg_layout(id self, SEL _cmd) {
    if (n31_orig_notes_bg_layout) ((void (*)(id, SEL))n31_orig_notes_bg_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned n = MSG_UINT(subs, sCount);
    for (unsigned i = 0; i < n; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v || !is_kind_of(v, "UIImageView")) continue;
        CGRect f = msg_rect(v, sFrame);
        if (f.size.w >= 300.0f && f.size.h <= 70.0f) {
            /* Scale torn-paper top (320x11) and bottom bar bg (320x57) to 240px width
             * so their vertical margin rule aligns at x=17 with NoteRuleView! */
            f.origin.x = 0.0f;
            f.size.w = gRealW;
            MSG_SET_RECT(v, sSetFrame, f);
            ((void (*)(id, SEL, int))objc_msgSend)(v, sel_registerName("setContentMode:"), 0);
        }
    }
}

static void n31_hook_notes_nav_layout(id self, SEL _cmd) {
    if (n31_orig_notes_nav_layout) ((void (*)(id, SEL))n31_orig_notes_nav_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned n = MSG_UINT(subs, sCount);
    id btns[8];
    unsigned nb = 0;
    id trashBtn = NULL;
    for (unsigned i = 0; i < n && nb < 8; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v || !is_kind_of(v, "UIButton")) continue;
        if (n31_view_is_hidden(v)) continue;
        if (is_kind_of(v, "TrashButton")) {
            trashBtn = v;
        } else {
            btns[nb++] = v;
        }
    }
    /* Sort non-trash buttons left-to-right (Back, Email, Forward), then append TrashButton last */
    for (unsigned i = 0; i < nb; i++) {
        for (unsigned j = i + 1; j < nb; j++) {
            if (msg_rect(btns[j], sFrame).origin.x < msg_rect(btns[i], sFrame).origin.x) {
                id t = btns[i]; btns[i] = btns[j]; btns[j] = t;
            }
        }
    }
    if (trashBtn && nb < 8) btns[nb++] = trashBtn;
    if (nb >= 2) {
        float pad = 12.0f;
        float bw = 42.0f;
        float span = (gRealW - 2.0f * pad - bw);
        for (unsigned i = 0; i < nb; i++) {
            CGRect f = msg_rect(btns[i], sFrame);
            f.origin.x = pad + (nb > 1 ? (span * (float)i / (float)(nb - 1)) : 0.0f);
            MSG_SET_RECT(btns[i], sSetFrame, f);
        }
    }
}

/* --- Calendar (iOS 2-6): Vertically align day title text with left/right chevrons --- */
static IMP n31_orig_cal_banner_layout = NULL;
static void n31_hook_cal_banner_layout(id self, SEL _cmd) {
    if (n31_orig_cal_banner_layout) ((void (*)(id, SEL))n31_orig_cal_banner_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned n = MSG_UINT(subs, sCount);
    CGRect bannerB = msg_rect(self, sBounds);
    float arrowMidY = bannerB.size.h * 0.5f;
    for (unsigned i = 0; i < n; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v) continue;
        if (is_kind_of(v, "CalendarArrowButton")) {
            CGRect f = msg_rect(v, sFrame);
            arrowMidY = f.origin.y + f.size.h * 0.5f;
            /* Tuck chevrons cleanly toward edges (x=10 / x=217) to maximize day title room */
            if (f.origin.x < bannerB.size.w * 0.5f) f.origin.x = 10.0f;
            else f.origin.x = bannerB.size.w - f.size.w - 10.0f;
            MSG_SET_RECT(v, sSetFrame, f);
        }
    }
    for (unsigned i = 0; i < n; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v) continue;
        const char *cn = class_getName(object_getClass(v));
        if (cn && (strstr(cn, "BannerNameView") != NULL || strstr(cn, "DayBannerTitle") != NULL ||
                   is_kind_of(v, "UILabel"))) {
            CGRect f = msg_rect(v, sFrame);
            /* Shift title view down +4px so baseline aligns vertically with chevrons */
            f.origin.x = 28.0f;
            f.size.w = bannerB.size.w - 56.0f;
            if (f.origin.y < 3.0f && f.size.h >= bannerB.size.h - 2.0f) {
                f.origin.y = 4.5f;
                f.size.h = bannerB.size.h - 4.5f;
            } else {
                f.origin.y = arrowMidY - f.size.h * 0.5f + 1.0f;
            }
            MSG_SET_RECT(v, sSetFrame, f);
        }
    }
}

/* --- Photos (iOS 2-6): Full-width square 4-column Saved Photos thumbnails --- */
static IMP n31_orig_pl_thumb_cell_layout = NULL;
static IMP n31_orig_pl_thumb_cell_setframe = NULL;
static IMP n31_orig_pl_album_cell_layout = NULL;
static IMP n31_orig_pl_table_row_height = NULL;
static IMP n31_orig_pl_table_set_row_height = NULL;
static IMP n31_orig_pl_album_height_for_row = NULL;
static int n31_in_pl_thumb = 0;

static void n31_apply_pl_thumb_cell_scale(id self, float rowTopY) {
    if (!self || !n31_is_240w_mode() || n31_in_pl_thumb) return;
    n31_in_pl_thumb = 1;
    /* PLThumbnailTableCell (iOS 2-3) and PLAlbumViewCell (iOS 4-6) lay out 4x75px + 5x4px = 320px
     * thumbnails in a 320x79 row. Setting bounds=320x79 + uniform 0.75x transform makes all 4
     * thumbnails crisp 56x56 squares spanning full 240px width with 1:1 aligned hit-testing &
     * selection highlight! */
    float sc = gRealW / 320.0f; /* 0.75 */
    CGRect nb = { { 0.0f, 0.0f }, { 320.0f, 79.0f } };
    MSG_SET_RECT(self, sSetBounds, nb);
    MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
    CGPoint ctr = { gRealW * 0.5f, rowTopY + (79.0f * sc * 0.5f) };
    MSG_SET_PT(self, sSetCenter, ctr);
    n31_in_pl_thumb = 0;
}

static void n31_hook_pl_thumb_cell_setframe(id self, SEL _cmd, CGRect f) {
    if (!n31_is_240w_mode() || n31_in_pl_thumb) {
        if (n31_orig_pl_thumb_cell_setframe)
            ((void (*)(id, SEL, CGRect))n31_orig_pl_thumb_cell_setframe)(self, _cmd, f);
        return;
    }
    if (f.size.w >= 230.0f && f.size.w <= 340.0f && f.size.h >= 50.0f && f.size.h <= 96.0f) {
        n31_in_pl_thumb = 1;
        CGAffineTransform idt = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        MSG_SET_XFORM(self, sSetTransform, idt);
        CGRect rf = { { f.origin.x, f.origin.y }, { 320.0f, 79.0f } };
        if (n31_orig_pl_thumb_cell_setframe)
            ((void (*)(id, SEL, CGRect))n31_orig_pl_thumb_cell_setframe)(self, _cmd, rf);
        n31_in_pl_thumb = 0;
        n31_apply_pl_thumb_cell_scale(self, f.origin.y);
        return;
    }
    if (n31_orig_pl_thumb_cell_setframe)
        ((void (*)(id, SEL, CGRect))n31_orig_pl_thumb_cell_setframe)(self, _cmd, f);
}

static void n31_hook_pl_thumb_cell_layout(id self, SEL _cmd) {
    if (n31_orig_pl_thumb_cell_layout) ((void (*)(id, SEL))n31_orig_pl_thumb_cell_layout)(self, _cmd);
    if (!n31_is_240w_mode() || n31_in_pl_thumb) return;
    CGRect f = msg_rect(self, sFrame);
    if (f.size.w >= 230.0f && f.size.w <= 340.0f && f.size.h >= 50.0f && f.size.h <= 96.0f) {
        n31_apply_pl_thumb_cell_scale(self, f.origin.y);
    }
}

static void n31_hook_pl_album_cell_layout(id self, SEL _cmd) {
    if (n31_orig_pl_album_cell_layout) ((void (*)(id, SEL))n31_orig_pl_album_cell_layout)(self, _cmd);
    if (!n31_is_240w_mode() || n31_in_pl_thumb) return;
    CGRect f = msg_rect(self, sFrame);
    if (f.size.w >= 230.0f && f.size.w <= 340.0f && f.size.h >= 50.0f && f.size.h <= 96.0f) {
        n31_apply_pl_thumb_cell_scale(self, f.origin.y);
    }
}

static float n31_hook_pl_table_row_height(id self, SEL _cmd) {
    float h = n31_orig_pl_table_row_height ? ((float (*)(id, SEL))n31_orig_pl_table_row_height)(self, _cmd) : 79.0f;
    if (n31_is_240w_mode() && h >= 74.0f && h <= 84.0f)
        return 60.0f; /* 79 * 0.75 = 59.25 -> exact 60px square thumbnail row pitch */
    return h;
}

static void n31_hook_pl_table_set_row_height(id self, SEL _cmd, float h) {
    if (n31_is_240w_mode() && h >= 74.0f && h <= 84.0f) h = 60.0f;
    if (n31_orig_pl_table_set_row_height)
        ((void (*)(id, SEL, float))n31_orig_pl_table_set_row_height)(self, _cmd, h);
}

static float n31_hook_pl_album_height_for_row(id self, SEL _cmd, id tv, id ip) {
    float h = n31_orig_pl_album_height_for_row ? ((float (*)(id, SEL, id, id))n31_orig_pl_album_height_for_row)(self, _cmd, tv, ip) : 79.0f;
    if (n31_is_240w_mode() && h >= 74.0f && h <= 84.0f) return 60.0f;
    return h;
}

/* --- Clock (iOS 2-6): World Clock, Stopwatch, Timer prefs & Add City search table --- */
static IMP n31_orig_wc_cell_layout = NULL;
static IMP n31_orig_lap_ctrl_layout = NULL;
static IMP n31_orig_timer_pref_layout = NULL;
static IMP n31_orig_mt_table_layout = NULL;
static int n31_in_wc_layout = 0;

static void n31_hook_wc_cell_layout(id self, SEL _cmd) {
    if (n31_orig_wc_cell_layout) ((void (*)(id, SEL))n31_orig_wc_cell_layout)(self, _cmd);
    if (!n31_is_240w_mode() || n31_in_wc_layout) return;
    n31_in_wc_layout = 1;
    /* WorldClockCell draws city name, analog clock, digital time & Today/Tomorrow across 320px.
     * Uniform 0.75x scale (320x92 -> 240x69 centered) keeps city name, analog face, AM/PM & day
     * completely unclipped and un-wrapped! */
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w >= 230.0f && b.size.w <= 340.0f && b.size.h >= 60.0f && b.size.h <= 110.0f) {
        if (b.size.w < 318.0f) {
            CGRect nb = { { 0.0f, 0.0f }, { 320.0f, b.size.h } };
            MSG_SET_RECT(self, sSetBounds, nb);
            if (n31_orig_wc_cell_layout) ((void (*)(id, SEL))n31_orig_wc_cell_layout)(self, _cmd);
        }
        float sc = gRealW / 320.0f;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = msg_point(self, sCenter);
        ctr.x = gRealW * 0.5f;
        MSG_SET_PT(self, sSetCenter, ctr);
    }
    n31_in_wc_layout = 0;
}

static void n31_hook_lap_ctrl_layout(id self, SEL _cmd) {
    if (n31_orig_lap_ctrl_layout) ((void (*)(id, SEL))n31_orig_lap_ctrl_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    /* LapControl lays out Start (x=23,w=126) & Reset/Lap (x=171,w=126) for 320px width.
     * Paint solid black behind LapControl (y-5..h+10) to mask the 320px trough outlines
     * drawn in StopwatchTimeView, and refit Start & Reset cleanly into 240px! */
    CGRect sf = msg_rect(self, sFrame);
    if (sf.origin.y >= 140.0f && sf.size.h >= 44.0f && sf.size.h < 54.0f) {
        sf.origin.y -= 5.0f;
        sf.size.h += 10.0f;
        MSG_SET_RECT(self, sSetFrame, sf);
    }
    Class clsCol = objc_getClass("UIColor");
    if (clsCol) {
        id blk = MSG_ID((id)clsCol, sel_registerName("blackColor"));
        if (blk) MSG_VOID1(self, sel_registerName("setBackgroundColor:"), blk);
    }
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned n = MSG_UINT(subs, sCount);
    id btns[4];
    unsigned nb = 0;
    for (unsigned i = 0; i < n && nb < 4; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v || n31_view_is_hidden(v)) continue;
        CGRect f = msg_rect(v, sFrame);
        if (f.size.w >= 60.0f && f.size.h >= 30.0f) btns[nb++] = v;
    }
    if (nb == 2) {
        if (msg_rect(btns[1], sFrame).origin.x < msg_rect(btns[0], sFrame).origin.x) {
            id t = btns[0]; btns[0] = btns[1]; btns[1] = t;
        }
        CGRect f0 = msg_rect(btns[0], sFrame);
        CGRect f1 = msg_rect(btns[1], sFrame);
        f0.origin.x = 10.0f;  f0.origin.y = 5.0f; f0.size.w = 105.0f;
        f1.origin.x = 125.0f; f1.origin.y = 5.0f; f1.size.w = 105.0f;
        MSG_SET_RECT(btns[0], sSetFrame, f0);
        MSG_SET_RECT(btns[1], sSetFrame, f1);
    }
}

static void n31_hook_timer_pref_layout(id self, SEL _cmd) {
    if (n31_orig_timer_pref_layout) ((void (*)(id, SEL))n31_orig_timer_pref_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    /* Fit "When Timer Ends" + ringtone name ("Marimba") cleanly in 240px and clamp 320px trough bg */
    id subs = MSG_ID(self, sSubviews);
    if (!subs) return;
    unsigned n = MSG_UINT(subs, sCount);
    for (unsigned i = 0; i < n; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v) continue;
        CGRect f = msg_rect(v, sFrame);
        if (is_kind_of(v, "UIImageView") && f.size.w > gRealW + 4.0f && f.size.w <= 340.0f) {
            f.origin.x = 0.0f;
            f.size.w = gRealW;
            MSG_SET_RECT(v, sSetFrame, f);
            ((void (*)(id, SEL, int))objc_msgSend)(v, sel_registerName("setContentMode:"), 0);
        } else if (is_kind_of(v, "UILabel") || is_kind_of(v, "UITextLabel")) {
            if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("setAdjustsFontSizeToFitWidth:")))
                MSG_SET_BOOL(v, sel_registerName("setAdjustsFontSizeToFitWidth:"), 1);
            if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("setMinimumFontSize:")))
                ((void (*)(id, SEL, float))objc_msgSend)(v, sel_registerName("setMinimumFontSize:"), 11.0f);
            if (f.origin.x < 40.0f && f.size.w > 110.0f) {
                f.origin.x = 16.0f;
                f.size.w = 118.0f;
                MSG_SET_RECT(v, sSetFrame, f);
            } else if (f.origin.x >= 130.0f && f.size.w > 4.0f) {
                f.origin.x = 136.0f;
                f.size.w = 66.0f;
                MSG_SET_RECT(v, sSetFrame, f);
            }
        }
    }
}

static void n31_hook_mt_table_layout(id self, SEL _cmd) {
    if (n31_orig_mt_table_layout) ((void (*)(id, SEL))n31_orig_mt_table_layout)(self, _cmd);
    if (!n31_is_240w_mode()) return;
    /* Fix Add City search table unexpected blue background & keyboard-height gap */
    id sup = MSG_ID(self, sSuperview);
    if (!sup) return;
    const char *scn = class_getName(object_getClass(sup));
    if (scn && (strstr(scn, "AddCity") != NULL || strstr(scn, "CityChooser") != NULL ||
                strstr(scn, "Search") != NULL || is_kind_of(sup, "UIView"))) {
        CGRect f = msg_rect(self, sFrame);
        /* Add City search table sits below search bar (y ~ 44..90) and above scaled keyboard */
        if (f.origin.y >= 40.0f && f.origin.y <= 100.0f && f.size.h >= 100.0f && f.size.h <= 220.0f) {
            float wantH = (gRealH - 154.0f) - f.origin.y;
            if (wantH > f.size.h + 2.0f) {
                f.size.h = wantH;
                MSG_SET_RECT(self, sSetFrame, f);
            }
            Class clsCol = objc_getClass("UIColor");
            if (clsCol) {
                id white = MSG_ID((id)clsCol, sel_registerName("whiteColor"));
                if (white) MSG_VOID1(self, sel_registerName("setBackgroundColor:"), white);
            }
        }
    }
}

/* ============================================================================
 * 5. Configurable Per-App Scaling (Scale to Fill / Fit / Stretch / 320x576 / Native)
 *    + Native iOS Settings "App Scaling" Controller (N31AppScalingController)
 * ============================================================================ */
static CGRect hook_screen_bounds(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    CGRect r;
    r.origin.x = 0.0f;
    r.origin.y = 0.0f;
    if (gScaleWindowMode == N31_SCALE_COMPAT) {
        r.size.w = gRealW; /* Native 240 width */
        r.size.h = 480.0f; /* Scaled height (480 -> 432) */
    } else {
        r.size.w = 320.0f;
        r.size.h = (gScaleWindowMode == N31_SCALE_320X576) ? 576.0f : 480.0f;
    }
    return r;
}

static CGRect hook_screen_appframe(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    CGRect r;
    r.origin.x = 0.0f;
    if (gScaleWindowMode == N31_SCALE_COMPAT) {
        /* 20px physical status bar / 0.90 sy = 22.2 virtual px -> 22px clears cleanly */
        r.size.w = gRealW;
        r.origin.y = 22.0f;
        r.size.h = 458.0f;
    } else if (gScaleWindowMode == N31_SCALE_320X576) {
        /* 20px physical status bar / 0.75 scale = 26.67 virtual px -> 27px clears status bar cleanly */
        r.size.w = 320.0f;
        r.origin.y = 27.0f;
        r.size.h = 549.0f;
    } else {
        r.size.w = 320.0f;
        r.origin.y = 20.0f;
        r.size.h = 460.0f;
    }
    return r;
}

static CGSize hook_hardware_screen_size(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    CGSize sz;
    if (gScaleWindowMode == N31_SCALE_COMPAT) {
        sz.w = gRealW;
        sz.h = 480.0f;
    } else {
        sz.w = 320.0f;
        sz.h = (gScaleWindowMode == N31_SCALE_320X576) ? 576.0f : 480.0f;
    }
    return sz;
}

static CGRect hook_screen_bounds_orient(id self, SEL _cmd, int orient) {
    (void)orient;
    return hook_screen_bounds(self, _cmd);
}

static void apply_window_gpu_scale(id win) {
    static int in_apply = 0;
    if (gScaleWindowMode == N31_SCALE_NATIVE || !win || in_apply) return;
    if (is_kind_of(win, "UIStatusBarWindow")) return;
    in_apply = 1;
    float vw = (gScaleWindowMode == N31_SCALE_COMPAT) ? gRealW : 320.0f;
    float vh = (gScaleWindowMode == N31_SCALE_320X576) ? 576.0f : 480.0f;
    float sx, sy;
    if (gScaleWindowMode == N31_SCALE_COMPAT) {
        /* Adaptive: More Compatible (native 240 width, scaled 480->432 height) */
        sx = 1.0f;
        sy = gRealH / vh; /* 432/480 = 0.90 */
    } else if (gScaleWindowMode == N31_SCALE_FILL) {
        /* Scale to Fill: preserve 1:1 aspect ratio, fill 432px height (0.90x -> 288x432, clips 24px L/R) */
        sx = sy = gRealH / vh; /* 432/480 = 0.90 */
    } else if (gScaleWindowMode == N31_SCALE_FIT) {
        /* Scale to Fit: preserve 1:1 aspect ratio, fit 240px width (0.75x -> 240x360, letterboxed) */
        sx = sy = gRealW / vw; /* 240/320 = 0.75 */
    } else if (gScaleWindowMode == N31_SCALE_STRETCH) {
        /* Stretch to Fill: fill 240x432 with zero cropping (sx=0.75, sy=0.90) */
        sx = gRealW / vw;
        sy = gRealH / vh;
    } else {
        /* 320x576 @ 0.75x -> exact 240x432 with 1:1 aspect ratio */
        sx = sy = gRealW / vw;
    }
    CGRect b = { { 0.0f, 0.0f }, { vw, vh } };
    CGPoint ctr = { gRealW * 0.5f, gRealH * 0.5f };
    MSG_SET_RECT(win, sSetBounds, b);
    MSG_SET_PT(win, sSetCenter, ctr);
    MSG_SET_XFORM(win, sSetTransform, make_scale(sx, sy));
    /* Ensure root subviews that laid out against native 240x432 (e.g. iOS 2 Calculator/Weather
     * via GraphicsServices or iOS 8-10 Calculator via FBSSceneSettings) expand to fill the full
     * virtual 320x480 window BEFORE the 0.75x0.90 GPU scale so they never double-shrink to 180x388! */
    if (vw > gRealW + 20.0f) {
        id subs = MSG_ID(win, sSubviews);
        if (subs) {
            unsigned n = MSG_UINT(subs, sCount);
            for (unsigned i = 0; i < n; i++) {
                id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
                if (!sv || is_kind_of(sv, "UIStatusBar")) continue;
                CGRect sf = msg_rect(sv, sFrame);
                if (sf.size.w >= gRealW - 6.0f && sf.size.w <= gRealW + 6.0f && sf.size.h >= 200.0f) {
                    sf.origin.x = 0.0f;
                    sf.size.w = vw;
                    if (sf.size.h <= gRealH + 6.0f)
                        sf.size.h = vh - sf.origin.y;
                    MSG_SET_RECT(sv, sSetFrame, sf);
                    MSG_VOID(sv, sel_registerName("setNeedsLayout"));
                }
            }
        }
    }
    in_apply = 0;
}

static IMP gOrigWindowInitFrame = NULL;
static IMP gOrigWindowInitContentRect = NULL;
static IMP gOrigWindowOrderFront = NULL;
static IMP gOrigWindowMakeKeyOrderFront = NULL;

static id hook_win_initframe(id self, SEL _cmd, CGRect f) {
    id res = gOrigWindowInitFrame ? ((id (*)(id, SEL, CGRect))gOrigWindowInitFrame)(self, _cmd, f) : self;
    apply_window_gpu_scale(res);
    return res;
}

static id hook_win_initcontentrect(id self, SEL _cmd, CGRect f) {
    id res = gOrigWindowInitContentRect ? ((id (*)(id, SEL, CGRect))gOrigWindowInitContentRect)(self, _cmd, f) : self;
    apply_window_gpu_scale(res);
    return res;
}

static void hook_win_setframe(id self, SEL _cmd, CGRect f) {
    if (gOrigWindowSetFrame) ((void (*)(id, SEL, CGRect))gOrigWindowSetFrame)(self, _cmd, f);
    apply_window_gpu_scale(self);
}

static void hook_win_layout(id self, SEL _cmd) {
    if (gOrigWindowLayout) ((void (*)(id, SEL))gOrigWindowLayout)(self, _cmd);
    apply_window_gpu_scale(self);
}

static void hook_win_makekey(id self, SEL _cmd) {
    if (gOrigWindowMakeKey) ((void (*)(id, SEL))gOrigWindowMakeKey)(self, _cmd);
    apply_window_gpu_scale(self);
}

static void hook_win_orderfront(id self, SEL _cmd, id sender) {
    if (gOrigWindowOrderFront) ((void (*)(id, SEL, id))gOrigWindowOrderFront)(self, _cmd, sender);
    apply_window_gpu_scale(self);
}

static void hook_win_makekey_orderfront(id self, SEL _cmd, id sender) {
    if (gOrigWindowMakeKeyOrderFront) ((void (*)(id, SEL, id))gOrigWindowMakeKeyOrderFront)(self, _cmd, sender);
    apply_window_gpu_scale(self);
}

/* Built-in default scaling mode when user has no override in com.n31.appscaling.plist */
static int default_mode_for_bundle_id(const char *bid) {
    if (!bid || !bid[0]) return N31_SCALE_NATIVE;

    /* Fixed-bitmap iOS 1-6 system apps with edge buttons/displays/VU meters:
     * Stretch to Fill keeps all 4 columns, digits, VU meter & toolbars 100% visible.
     * iOS 7-10 (SBLockScreenManager present) use Auto Layout and render natively at 240x432! */
    if (!objc_getClass("SBLockScreenManager")) {
        if (strcmp(bid, "com.apple.calculator") == 0) return N31_SCALE_STRETCH;
        if (strcmp(bid, "com.apple.weather") == 0) return N31_SCALE_STRETCH;
        if (strcmp(bid, "com.apple.VoiceMemos") == 0) return N31_SCALE_STRETCH;
    }
    if (strcmp(bid, "com.apple.reminders") == 0 && !objc_getClass("SBWorkspace")) {
        /* iOS 5 Reminders uses a fixed-320px paged paper card + top segmented header */
        return N31_SCALE_STRETCH;
    }

    /* All other built-in Apple apps (including hidden SpringBoard apps!) and N31 apps
     * default to Native 240x432 (Adaptive: Sharper Text). */
    if (strncmp(bid, "com.apple.", 10) == 0 || strncmp(bid, "com.n31.", 8) == 0)
        return N31_SCALE_NATIVE;

    /* Third-party apps & games: default to Scale to Fill */
    return N31_SCALE_FILL;
}

static int classify_bundle_id(const char *bid) {
    if (!bid || !bid[0]) return N31_SCALE_NATIVE;
    /* Never scale SpringBoard or Settings themselves */
    if (strcmp(bid, "com.apple.springboard") == 0 ||
        strcmp(bid, "com.apple.Preferences") == 0) {
        return N31_SCALE_NATIVE;
    }
    /* Check user override in /var/mobile/Library/Preferences/com.n31.appscaling.plist */
    Class clsDict = objc_getClass("NSDictionary");
    if (clsDict) {
        id dict = MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), nsstr(N31_SCALING_PLIST));
        if (dict) {
            id val = MSG_ID1(dict, sel_registerName("objectForKey:"), nsstr(bid));
            if (val) {
                int m = MSG_INT(val, sel_registerName("intValue"));
                if (m >= N31_SCALE_NATIVE && m <= N31_SCALE_COMPAT) {
                    return m;
                }
            }
        }
    }
    return default_mode_for_bundle_id(bid);
}

/* ============================================================================
 * 6. Native iOS Settings -> "Zoom" Controller (N31AppScalingController)
 *    + Multi-Section Zoom Mode Picker (N31AppZoomPickerController)
 *    + Bottom "Advanced" -> "Disable Lock Screen" Section
 * ============================================================================ */
static id load_scaling_prefs_mutable(void) {
    Class clsMD = objc_getClass("NSMutableDictionary");
    if (!clsMD) return NULL;
    id d = MSG_ID1((id)clsMD, sel_registerName("dictionaryWithContentsOfFile:"), nsstr(N31_SCALING_PLIST));
    if (!d) d = MSG_ID((id)clsMD, sel_registerName("dictionary"));
    return d;
}

static int n31_saved_mode_for_bid(id bidObj) {
    if (!bidObj) return N31_SCALE_AUTO;
    id dict = load_scaling_prefs_mutable();
    id val = dict ? MSG_ID1(dict, sel_registerName("objectForKey:"), bidObj) : NULL;
    if (val) {
        int m = MSG_INT(val, sel_registerName("intValue"));
        if (m >= N31_SCALE_NATIVE && m <= N31_SCALE_COMPAT) return m;
    }
    return N31_SCALE_AUTO;
}

static void n31_save_mode_for_bid(id bidObj, int m) {
    if (!bidObj) return;
    id dict = load_scaling_prefs_mutable();
    if (!dict) return;
    if (m == N31_SCALE_AUTO) {
        MSG_VOID1(dict, sel_registerName("removeObjectForKey:"), bidObj);
    } else {
        MSG_VOID2(dict, sel_registerName("setObject:forKey:"), nsnum_int(m), bidObj);
    }
    ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(
        dict, sel_registerName("writeToFile:atomically:"), nsstr(N31_SCALING_PLIST), 1);
    int (*fn_chmod)(const char *, unsigned int) = (int (*)(const char *, unsigned int))dlsym((void *)-2, "chmod");
    if (fn_chmod) fn_chmod(N31_SCALING_PLIST, 0644);
}

static const char *n31_zoom_title_for_mode(int m) {
    switch (m) {
        case N31_SCALE_NATIVE:  return "Sharper Text";
        case N31_SCALE_COMPAT:  return "More Compatible";
        case N31_SCALE_FILL:    return "Scale to Fill";
        case N31_SCALE_FIT:     return "Scale to Fit";
        case N31_SCALE_STRETCH: return "Stretch to Fill";
        case N31_SCALE_320X576: return "More Compatible";
        default:                return "Automatic";
    }
}

static id n31_scaling_get_val(id self, SEL _cmd, id spec) {
    (void)self; (void)_cmd;
    if (!spec) return nsstr("Automatic");
    id bidObj = MSG_ID1(spec, sel_registerName("propertyForKey:"), nsstr("id"));
    return nsstr(n31_zoom_title_for_mode(n31_saved_mode_for_bid(bidObj)));
}

static void n31_scaling_set_val(id self, SEL _cmd, id value, id spec) {
    (void)self; (void)_cmd;
    if (!spec || !value) return;
    id bidObj = MSG_ID1(spec, sel_registerName("propertyForKey:"), nsstr("id"));
    n31_save_mode_for_bid(bidObj, MSG_INT(value, sel_registerName("intValue")));
}

static id n31_make_settings_icon(int kind) {
    /* Render a crisp native-looking 29x29 rounded-rect Settings row icon in memory
     * (~5 us once per Settings launch, cached — zero NAND reads or PNG decode):
     *   kind == 0: App Scaling (iOS blue gradient + white framed expand arrows) */
    static id cached[2] = { NULL, NULL };
    if (kind < 0 || kind > 1) return NULL;
    if (cached[kind]) return cached[kind];

    Class clsImg = objc_getClass("UIImage");
    void *(*fn_rgb)(void) = (void *(*)(void))dlsym((void *)-2, "CGColorSpaceCreateDeviceRGB");
    void *(*fn_prov)(void *, const void *, size_t, void *) =
        (void *(*)(void *, const void *, size_t, void *))dlsym((void *)-2, "CGDataProviderCreateWithData");
    void *(*fn_img)(size_t, size_t, size_t, size_t, size_t, void *, uint32_t, void *, const void *, int, int) =
        (void *(*)(size_t, size_t, size_t, size_t, size_t, void *, uint32_t, void *, const void *, int, int))
        dlsym((void *)-2, "CGImageCreate");
    void (*fn_rel)(void *) = (void (*)(void *))dlsym((void *)-2, "CFRelease");
    if (!clsImg || !fn_rgb || !fn_prov || !fn_img || !fn_rel) return NULL;

    /* 32-pixel (128-byte) aligned stride + native iOS BGRA8888 (0x2002 = PremultipliedFirst | 32Little) */
    static uint32_t px[2][29 * 32];
    uint32_t *buf = px[kind];
    for (int i = 0; i < 29 * 32; i++) buf[i] = 0u;
    for (int y = 0; y < 29; y++) {
        /* Pure integer vertical iOS gradient (zero float overhead) */
        int r, g, b;
        if (kind == 0) {
            r = 38 - (y * 30) / 28;   /* 38 -> 8 */
            g = 172 - (y * 68) / 28;  /* 172 -> 104 */
            b = 255 - (y * 28) / 28;  /* 255 -> 227 */
        } else {
            r = 112 - (y * 30) / 28;
            g = 124 - (y * 30) / 28;
            b = 144 - (y * 30) / 28;
        }
        /* Subtle iOS 6 top gloss sheen */
        if (y < 13) {
            int sheen = (13 - y) * 2;
            r += sheen; if (r > 255) r = 255;
            g += sheen; if (g > 255) g = 255;
            b += sheen; if (b > 255) b = 255;
        }
        for (int x = 0; x < 29; x++) {
            /* Rounded square mask (corner radius 6 px, integer AA) */
            int dx = (x < 6) ? (6 - x) : ((x > 22) ? (x - 22) : 0);
            int dy = (y < 6) ? (6 - y) : ((y > 22) ? (y - 22) : 0);
            int dist2 = dx * dx + dy * dy;
            int alpha = 255;
            if (dist2 > 36) {
                if (dist2 >= 49) alpha = 0;
                else alpha = (255 * (49 - dist2)) / 13;
            }
            int pr = r, pg = g, pb = b;
            /* Crisp 1px subtle border */
            if (alpha > 0 && (x == 0 || x == 28 || y == 0 || y == 28 || (dist2 >= 26 && dist2 <= 36))) {
                pr = (pr * 82) / 100;
                pg = (pg * 82) / 100;
                pb = (pb * 82) / 100;
            }
            /* Crisp white 2px display frame + opposing diagonal expand arrows */
            int glyph = 0;
            if (kind == 0) {
                int outer = ((x == 5 || x == 6 || x == 22 || x == 23) && y >= 5 && y <= 23) ||
                            ((y == 5 || y == 6 || y == 22 || y == 23) && x >= 5 && x <= 23);
                int tl_arr = ((x >= 9 && x <= 13 && (y == 9 || y == 10)) ||
                              (y >= 9 && y <= 13 && (x == 9 || x == 10)) ||
                              (x >= 10 && x <= 13 && (y == x || y == x - 1)));
                int br_arr = ((x >= 15 && x <= 19 && (y == 18 || y == 19)) ||
                              (y >= 15 && y <= 19 && (x == 18 || x == 19)) ||
                              (x >= 15 && x <= 18 && (y == x || y == x + 1)));
                glyph = outer || tl_arr || br_arr;
            } else {
                /* Crisp white 3-bar sliders glyph for Advanced */
                int b1 = ((y == 8 || y == 9) && x >= 6 && x <= 22) ||
                         (y >= 6 && y <= 11 && x >= 10 && x <= 13);
                int b2 = ((y == 14 || y == 15) && x >= 6 && x <= 22) ||
                         (y >= 12 && y <= 17 && x >= 17 && x <= 20);
                int b3 = ((y == 20 || y == 21) && x >= 6 && x <= 22) ||
                         (y >= 18 && y <= 23 && x >= 11 && x <= 14);
                glyph = b1 || b2 || b3;
            }
            if (glyph && alpha > 200) { pr = 255; pg = 255; pb = 255; }
            pr = (pr * alpha) / 255;
            pg = (pg * alpha) / 255;
            pb = (pb * alpha) / 255;
            /* Native iOS BGRA8888 little-endian: byte0=B, byte1=G, byte2=R, byte3=A */
            buf[y * 32 + x] = ((uint32_t)alpha << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | (uint32_t)pb;
        }
    }

    void *cs = fn_rgb();
    void *prov = cs ? fn_prov(NULL, buf, 29 * 32 * 4, NULL) : NULL;
    /* kCGImageAlphaPremultipliedFirst (2) | kCGBitmapByteOrder32Little (0x2000) = 0x2002 */
    void *cg = prov ? fn_img(29, 29, 8, 32, 32 * 4, cs, 0x2002u, prov, NULL, 0, 0) : NULL;
    id ui = NULL;
    if (cg) {
        SEL selCG = sel_registerName("imageWithCGImage:");
        SEL selRef = sel_registerName("initWithImageRef:");
        if (class_getInstanceMethod(object_getClass((id)clsImg), selCG)) {
            ui = ((id (*)(id, SEL, void *))objc_msgSend)((id)clsImg, selCG, cg);
            if (ui) MSG_ID(ui, sel_registerName("retain"));
        } else if (class_getInstanceMethod(clsImg, selRef)) {
            id a = MSG_ID((id)clsImg, sel_registerName("alloc"));
            ui = a ? ((id (*)(id, SEL, void *))objc_msgSend)(a, selRef, cg) : NULL;
        }
    }
    if (ui) {
        cached[kind] = ui;
    }
    if (cg) fn_rel(cg);
    if (prov) fn_rel(prov);
    if (cs) fn_rel(cs);
    return cached[kind];
}

static id n31_resolve_localized_app_name(id bundlePath, id info, id bidObj) {
    Class clsDict = objc_getClass("NSDictionary");
    Class clsBundle = objc_getClass("NSBundle");
    id nameObj = NULL;
    /* 1. Try SpringBoard's LocalizedApplicationNames.strings (authoritative on iOS 2-6!) */
    if (clsDict && bidObj) {
        static id sSbAppNames = NULL;
        static int sSbAppNamesLoaded = 0;
        if (!sSbAppNamesLoaded) {
            sSbAppNamesLoaded = 1;
            static const char *const kSbPaths[] = {
                "/System/Library/CoreServices/SpringBoard.app/en.lproj/LocalizedApplicationNames.strings",
                "/System/Library/CoreServices/SpringBoard.app/English.lproj/LocalizedApplicationNames.strings",
            };
            for (int i = 0; i < 2 && !sSbAppNames; i++) {
                id d = MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), nsstr(kSbPaths[i]));
                if (d) sSbAppNames = MSG_ID(d, sel_registerName("retain"));
            }
        }
        if (sSbAppNames) {
            nameObj = MSG_ID1(sSbAppNames, sel_registerName("objectForKey:"), bidObj);
            if (!nameObj) {
                const char *bs = MSG_CSTR(bidObj, sel_registerName("UTF8String"));
                if (bs && strcmp(bs, "com.apple.mobileipod") == 0)
                    nameObj = MSG_ID1(sSbAppNames, sel_registerName("objectForKey:"), nsstr("com.apple.mobileipod-AudioPlayer"));
                else if (bs && strcmp(bs, "com.apple.mobileslideshow") == 0)
                    nameObj = MSG_ID1(sSbAppNames, sel_registerName("objectForKey:"), nsstr("com.apple.mobileslideshow-Photos"));
            }
        }
    }
    /* 2. Try NSBundle localizedInfoDictionary (honors system locale + InfoPlist.strings) */
    if (!nameObj && clsBundle && bundlePath) {
        id b = MSG_ID1((id)clsBundle, sel_registerName("bundleWithPath:"), bundlePath);
        id linfo = b ? MSG_ID(b, sel_registerName("localizedInfoDictionary")) : NULL;
        if (linfo) {
            nameObj = MSG_ID1(linfo, sel_registerName("objectForKey:"), nsstr("CFBundleDisplayName"));
            if (!nameObj) nameObj = MSG_ID1(linfo, sel_registerName("objectForKey:"), nsstr("CFBundleName"));
        }
    }
    /* 3. Fallback: read en.lproj / English.lproj InfoPlist.strings directly */
    if (!nameObj && clsDict && bundlePath) {
        static const char *const kLprojs[] = { "en.lproj/InfoPlist.strings", "English.lproj/InfoPlist.strings" };
        for (int i = 0; i < 2 && !nameObj; i++) {
            id sp = MSG_ID1(bundlePath, sel_registerName("stringByAppendingPathComponent:"), nsstr(kLprojs[i]));
            id sd = sp ? MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), sp) : NULL;
            if (sd) {
                nameObj = MSG_ID1(sd, sel_registerName("objectForKey:"), nsstr("CFBundleDisplayName"));
                if (!nameObj) nameObj = MSG_ID1(sd, sel_registerName("objectForKey:"), nsstr("CFBundleName"));
            }
        }
    }
    /* 4. Built-in Apple bundle ID localized name table (runs BEFORE raw non-localized
     *    Info.plist CFBundleName so iOS 2/3 never show MobileTimer/MobileCal/MobileSlideShow!) */
    if (bidObj) {
        const char *bs = MSG_CSTR(bidObj, sel_registerName("UTF8String"));
        const char *nm = nameObj ? MSG_CSTR(nameObj, sel_registerName("UTF8String")) : NULL;
        int is_raw_internal = (!nm || strncmp(nm, "com.apple.", 10) == 0 ||
                               strncmp(nm, "Mobile", 6) == 0 ||
                               strcmp(nm, "AppStore") == 0 || strcmp(nm, "VoiceMemos") == 0 ||
                               strcmp(nm, "GameCenter") == 0 || strcmp(nm, "Preferences") == 0 ||
                               strcmp(nm, "Passbook") == 0 || strcmp(nm, "Bridge") == 0 ||
                               strcmp(nm, "Nike") == 0);
        if (bs && is_raw_internal) {
            static const struct { const char *bid; const char *name; } kKnown[] = {
                { "com.apple.mobilemail",              "Mail" },
                { "com.apple.mobilecal",               "Calendar" },
                { "com.apple.mobileslideshow",         "Photos" },
                { "com.apple.mobileslideshow-Photos",  "Photos" },
                { "com.apple.MobileAddressBook",       "Contacts" },
                { "com.apple.youtube",                 "YouTube" },
                { "com.apple.stocks",                  "Stocks" },
                { "com.apple.Maps",                    "Maps" },
                { "com.apple.weather",                 "Weather" },
                { "com.apple.mobilenotes",             "Notes" },
                { "com.apple.mobiletimer",             "Clock" },
                { "com.apple.calculator",              "Calculator" },
                { "com.apple.MobileStore",             "iTunes" },
                { "com.apple.AppStore",                "App Store" },
                { "com.apple.Preferences",             "Settings" },
                { "com.apple.mobilesafari",            "Safari" },
                { "com.apple.mobileipod",              "Music" },
                { "com.apple.mobileipod-AudioPlayer",  "Music" },
                { "com.apple.mobileipod-VideoPlayer",  "Videos" },
                { "com.apple.Music",                   "Music" },
                { "com.apple.videos",                  "Videos" },
                { "com.apple.VoiceMemos",              "Voice Memos" },
                { "com.apple.compass",                 "Compass" },
                { "com.apple.gamecenter",              "Game Center" },
                { "com.apple.reminders",               "Reminders" },
                { "com.apple.MobileSMS",               "Messages" },
                { "com.apple.Passbook",                "Wallet" },
                { "com.apple.podcasts",                "Podcasts" },
                { "com.apple.nike",                    "Nike + iPod" },
                { "com.apple.facetime",                "FaceTime" },
                { "com.apple.Health",                  "Health" },
                { "com.apple.Home",                    "Home" },
                { "com.apple.iBooks",                  "iBooks" },
                { "com.apple.tips",                    "Tips" },
                { "com.apple.news",                    "News" },
                { "com.apple.Bridge",                  "Watch" },
                { "com.apple.camera",                  "Camera" },
                { "com.apple.tv",                      "TV" },
                { "com.apple.mobilephone",             "Phone" },
                { "com.apple.findmyfriends",           "Find Friends" },
                { "com.apple.mobileme.fmip1",          "Find iPhone" },
                { NULL, NULL }
            };
            for (int i = 0; kKnown[i].bid; i++) {
                if (strcmp(bs, kKnown[i].bid) == 0) {
                    nameObj = nsstr(kKnown[i].name);
                    break;
                }
            }
        }
    }
    /* 5. Fallback: Info.plist CFBundleDisplayName / CFBundleName */
    if (!nameObj && info) nameObj = MSG_ID1(info, sel_registerName("objectForKey:"), nsstr("CFBundleDisplayName"));
    if (!nameObj && info) nameObj = MSG_ID1(info, sel_registerName("objectForKey:"), nsstr("CFBundleName"));
    if (!nameObj) nameObj = bidObj;
    /* Strip ~iphone / ~ipod suffix */
    const char *rawNm = nameObj ? MSG_CSTR(nameObj, sel_registerName("UTF8String")) : NULL;
    if (rawNm) {
        const char *tilde = strstr(rawNm, "~iphone");
        if (!tilde) tilde = strstr(rawNm, "~ipod");
        if (tilde && tilde > rawNm) {
            nameObj = ((id (*)(id, SEL, unsigned int))objc_msgSend)(
                nameObj, sel_registerName("substringToIndex:"), (unsigned int)(tilde - rawNm));
        }
    }
    return nameObj;
}

static int n31_compare_specifiers(id a, id b, void *ctx) {
    (void)ctx;
    SEL sName = sel_registerName("name");
    id na = a ? MSG_ID(a, sName) : NULL;
    id nb = b ? MSG_ID(b, sName) : NULL;
    if (!na && !nb) return 0;
    if (!na) return -1;
    if (!nb) return 1;
    return ((int (*)(id, SEL, id))objc_msgSend)(na, sel_registerName("caseInsensitiveCompare:"), nb);
}

static void n31_collect_sb_strings(id obj, id outSet) {
    if (!obj || !outSet) return;
    if (is_kind_of(obj, "NSString")) {
        MSG_VOID1(outSet, sel_registerName("addObject:"), obj);
        /* Strip iOS 2/3 role suffix (e.g. com.apple.mobileipod-AudioPlayer -> com.apple.mobileipod) */
        const char *s = MSG_CSTR(obj, sel_registerName("UTF8String"));
        if (s && strncmp(s, "com.apple.", 10) == 0) {
            const char *dash = s;
            while (*dash && *dash != '-') dash++;
            if (*dash == '-' && dash > s) {
                id base = ((id (*)(id, SEL, unsigned int))objc_msgSend)(
                    obj, sel_registerName("substringToIndex:"), (unsigned int)(dash - s));
                if (base) MSG_VOID1(outSet, sel_registerName("addObject:"), base);
            }
        }
    } else if (is_kind_of(obj, "NSArray")) {
        unsigned int n = MSG_UINT(obj, sCount);
        for (unsigned int i = 0; i < n; i++)
            n31_collect_sb_strings(MSG_ID_UINT(obj, sObjAtIdx, i), outSet);
    } else if (is_kind_of(obj, "NSDictionary")) {
        id did = MSG_ID1(obj, sel_registerName("objectForKey:"), nsstr("displayIdentifier"));
        if (did) n31_collect_sb_strings(did, outSet);
        id im = MSG_ID1(obj, sel_registerName("objectForKey:"), nsstr("iconMatrix"));
        if (im) n31_collect_sb_strings(im, outSet);
        id il = MSG_ID1(obj, sel_registerName("objectForKey:"), nsstr("iconLists"));
        if (il) n31_collect_sb_strings(il, outSet);
        id bb = MSG_ID1(obj, sel_registerName("objectForKey:"), nsstr("buttonBar"));
        if (bb) n31_collect_sb_strings(bb, outSet);
    }
}

static id n31_load_visible_sb_apps(void) {
    Class clsDict = objc_getClass("NSDictionary");
    Class clsMS = objc_getClass("NSMutableSet");
    if (!clsDict || !clsMS) return NULL;
    id set = MSG_ID((id)clsMS, sel_registerName("set"));
    static const char *const kPaths[] = {
        "/var/mobile/Library/SpringBoard/IconState.plist",
        "/var/mobile/Library/SpringBoard/DesiredIconState.plist",
    };
    for (int i = 0; i < 2; i++) {
        id d = MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), nsstr(kPaths[i]));
        if (d) {
            n31_collect_sb_strings(d, set);
            if (MSG_UINT(set, sCount) >= 5u) return set;
        }
    }
    return (MSG_UINT(set, sCount) >= 5u) ? set : NULL;
}

static int n31_info_is_hidden_app(id info) {
    if (!info) return 0;
    id tags = MSG_ID1(info, sel_registerName("objectForKey:"), nsstr("SBAppTags"));
    if (tags && is_kind_of(tags, "NSArray")) {
        unsigned int n = MSG_UINT(tags, sCount);
        for (unsigned int i = 0; i < n; i++) {
            id t = MSG_ID_UINT(tags, sObjAtIdx, i);
            const char *ts = t ? MSG_CSTR(t, sel_registerName("UTF8String")) : NULL;
            if (ts && strcmp(ts, "hidden") == 0) return 1;
        }
    }
    return 0;
}

static void add_app_specifier_from_bundle(id arr, id bundlePath, id seenSet, id visibleSBSet, int isBuiltIn) {
    Class clsDict = objc_getClass("NSDictionary");
    Class clsSpec = objc_getClass("PSSpecifier");
    Class clsPicker = objc_getClass("N31AppZoomPickerController");
    if (!clsDict || !clsSpec || !clsPicker || !bundlePath) return;

    id infoPath = MSG_ID1(bundlePath, sel_registerName("stringByAppendingPathComponent:"), nsstr("Info.plist"));
    id info = MSG_ID1((id)clsDict, sel_registerName("dictionaryWithContentsOfFile:"), infoPath);
    if (!info) return;
    id bidObj = MSG_ID1(info, sel_registerName("objectForKey:"), nsstr("CFBundleIdentifier"));
    if (!bidObj) return;
    const char *bid = MSG_CSTR(bidObj, sel_registerName("UTF8String"));
    if (!bid || !bid[0]) return;
    if (strcmp(bid, "com.apple.springboard") == 0 ||
        strcmp(bid, "com.apple.Preferences") == 0 ||
        n31_info_is_hidden_app(info)) {
        return;
    }
    if (isBuiltIn) {
        if (visibleSBSet) {
            if (!MSG_BOOL1(visibleSBSet, sel_registerName("containsObject:"), bidObj))
                return;
        } else if (strcmp(bid, "com.apple.WebSheet") == 0 ||
                   strcmp(bid, "com.apple.AdSheet") == 0 ||
                   strcmp(bid, "com.apple.AdSheetPhone") == 0 ||
                   strcmp(bid, "com.apple.camera") == 0 ||
                   strcmp(bid, "com.apple.iPodOut") == 0 ||
                   strcmp(bid, "com.apple.webapp") == 0 ||
                   strcmp(bid, "com.apple.nike") == 0 ||
                   strcmp(bid, "com.apple.TrustMe") == 0 ||
                   strcmp(bid, "com.apple.DemoApp") == 0 ||
                   strcmp(bid, "com.apple.fieldtest") == 0 ||
                   strcmp(bid, "com.apple.iosdiagnostics") == 0 ||
                   strcmp(bid, "com.apple.DiagnosticsService") == 0 ||
                   strcmp(bid, "com.apple.AccountAuthenticationDialog") == 0 ||
                   strcmp(bid, "com.apple.purplebuddy") == 0 ||
                   strcmp(bid, "com.apple.PreBoard") == 0) {
            return;
        }
    }
    if (MSG_BOOL1(seenSet, sel_registerName("containsObject:"), bidObj)) return;
    MSG_VOID1(seenSet, sel_registerName("addObject:"), bidObj);

    id nameObj = n31_resolve_localized_app_name(bundlePath, info, bidObj);

    /* Built-in Apps rows stay clean in master table view (no selected-mode value text);
     * mode is shown via checkmark after the user drills in. */
    id sp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nameObj,
        NULL, /* target filled by controller */
        NULL,
        isBuiltIn ? NULL : sel_registerName("getScaleForSpecifier:"),
        clsPicker,
        isBuiltIn ? 1 /* PSLinkCell */ : 2 /* PSLinkListCell */,
        NULL);
    if (!sp) return;
    MSG_VOID2(sp, sel_registerName("setProperty:forKey:"), bidObj, nsstr("id"));
    MSG_VOID1(arr, sel_registerName("addObject:"), sp);
}

static id n31_get_disable_lock_screen(id self, SEL _cmd, id spec) {
    (void)self; (void)_cmd; (void)spec;
    return nsnum_int(n31_dont_lock_ever() ? 1 : 0);
}

static void n31_set_disable_lock_screen(id self, SEL _cmd, id value, id spec) {
    (void)self; (void)_cmd; (void)spec;
    if (!value) return;
    id dict = load_scaling_prefs_mutable();
    if (!dict) return;
    int disableLock = MSG_INT(value, sel_registerName("intValue")) ? 1 : 0;
    /* N31SlideToUnlock=0 disables lock screen; N31SlideToUnlock=1 enables lock screen */
    MSG_VOID2(dict, sel_registerName("setObject:forKey:"), nsnum_int(disableLock ? 0 : 1), nsstr("N31SlideToUnlock"));
    ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(
        dict, sel_registerName("writeToFile:atomically:"), nsstr(N31_SCALING_PLIST), 1);
    int (*fn_chmod)(const char *, unsigned int) = (int (*)(const char *, unsigned int))dlsym((void *)-2, "chmod");
    if (fn_chmod) fn_chmod(N31_SCALING_PLIST, 0644);
}

static id n31_get_screenshot_mode(id self, SEL _cmd, id spec) {
    (void)self; (void)_cmd; (void)spec;
    return nsnum_int(n31_screenshot_mode() ? 1 : 0);
}

static void n31_set_screenshot_mode(id self, SEL _cmd, id value, id spec) {
    (void)self; (void)_cmd; (void)spec;
    if (!value) return;
    id dict = load_scaling_prefs_mutable();
    if (!dict) return;
    int on = MSG_INT(value, sel_registerName("intValue")) ? 1 : 0;
    MSG_VOID2(dict, sel_registerName("setObject:forKey:"), nsnum_int(on), nsstr("N31ScreenshotMode"));
    ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(
        dict, sel_registerName("writeToFile:atomically:"), nsstr(N31_SCALING_PLIST), 1);
    int (*fn_chmod)(const char *, unsigned int) = (int (*)(const char *, unsigned int))dlsym((void *)-2, "chmod");
    if (fn_chmod) fn_chmod(N31_SCALING_PLIST, 0644);
    unsigned int (*fn_notify_post)(const char *) = (unsigned int (*)(const char *))dlsym((void *)-2, "notify_post");
    if (fn_notify_post) fn_notify_post("com.n31.screenshotmode");
}

static void n31_scan_container_apps(id fm, id basePath, id appSpecs, id seen) {
    id usrList = MSG_ID2(fm, sel_registerName("contentsOfDirectoryAtPath:error:"), basePath, NULL);
    if (!usrList) return;
    unsigned int n = MSG_UINT(usrList, sCount);
    for (unsigned int i = 0; i < n; i++) {
        id uuid = MSG_ID_UINT(usrList, sObjAtIdx, i);
        id subDir = MSG_ID1(basePath, sel_registerName("stringByAppendingPathComponent:"), uuid);
        id subList = MSG_ID2(fm, sel_registerName("contentsOfDirectoryAtPath:error:"), subDir, NULL);
        if (!subList) continue;
        unsigned int m = MSG_UINT(subList, sCount);
        for (unsigned int j = 0; j < m; j++) {
            id entry = MSG_ID_UINT(subList, sObjAtIdx, j);
            const char *es = entry ? MSG_CSTR(entry, sel_registerName("UTF8String")) : NULL;
            if (es && strstr(es, ".app")) {
                id full = MSG_ID1(subDir, sel_registerName("stringByAppendingPathComponent:"), entry);
                add_app_specifier_from_bundle(appSpecs, full, seen, NULL, 0);
            }
        }
    }
}

/* Multi-section per-app Zoom picker (Automatic / Adaptive / Scaled) */
struct n31_super_call { id receiver; Class super_class; };

static id n31_picker_make_row(Class clsSpec, const char *title, int mode) {
    id sp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr(title), NULL, NULL, NULL, NULL, 3 /* PSListItemCell */, NULL);
    if (sp) {
        MSG_VOID2(sp, sel_registerName("setProperty:forKey:"), nsnum_int(mode), nsstr("N31ZoomMode"));
    }
    return sp;
}

static id n31_picker_specifiers(id self, SEL _cmd) {
    (void)_cmd;
    id existing = get_ivar_id(self, "_specifiers", 0);
    if (existing) return existing;

    Class clsMA = objc_getClass("NSMutableArray");
    Class clsSpec = objc_getClass("PSSpecifier");
    if (!clsMA || !clsSpec) return NULL;
    id arr = MSG_ID((id)clsMA, sel_registerName("array"));

    /* Section 0: Automatic */
    id g0 = MSG_ID((id)clsSpec, sel_registerName("emptyGroupSpecifier"));
    if (g0) MSG_VOID1(arr, sel_registerName("addObject:"), g0);
    id rAuto = n31_picker_make_row(clsSpec, "Automatic", N31_SCALE_AUTO);
    if (rAuto) MSG_VOID1(arr, sel_registerName("addObject:"), rAuto);

    /* Section 1: Adaptive (Sharper Text = Native, More Compatible = Native width + scaled height) */
    id g1 = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Adaptive"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (g1) MSG_VOID1(arr, sel_registerName("addObject:"), g1);
    id rSharp = n31_picker_make_row(clsSpec, "Sharper Text", N31_SCALE_NATIVE);
    id rCompat = n31_picker_make_row(clsSpec, "More Compatible", N31_SCALE_COMPAT);
    if (rSharp) MSG_VOID1(arr, sel_registerName("addObject:"), rSharp);
    if (rCompat) MSG_VOID1(arr, sel_registerName("addObject:"), rCompat);

    /* Section 2: Scaled (Scale to Fill / Scale to Fit / Stretch to Fill) */
    id g2 = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Scaled"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (g2) {
        MSG_VOID2(g2, sel_registerName("setProperty:forKey:"),
                  nsstr("Changes take effect the next time this app is launched."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), g2);
    }
    id rFill = n31_picker_make_row(clsSpec, "Scale to Fill", N31_SCALE_FILL);
    id rFit  = n31_picker_make_row(clsSpec, "Scale to Fit", N31_SCALE_FIT);
    id rStr  = n31_picker_make_row(clsSpec, "Stretch to Fill", N31_SCALE_STRETCH);
    if (rFill) MSG_VOID1(arr, sel_registerName("addObject:"), rFill);
    if (rFit)  MSG_VOID1(arr, sel_registerName("addObject:"), rFit);
    if (rStr)  MSG_VOID1(arr, sel_registerName("addObject:"), rStr);

    id retained = MSG_ID(arr, sel_registerName("retain"));
    set_ivar_id(self, "_specifiers", retained);
    return retained;
}

static id n31_picker_spec_for_ip(id self, id indexPath) {
    if (!self || !indexPath) return NULL;
    SEL sSpecAtIP = sel_registerName("specifierAtIndexPath:");
    if (MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sSpecAtIP)) {
        id sp = MSG_ID1(self, sSpecAtIP, indexPath);
        if (sp) return sp;
    }
    SEL sIdxForIP = sel_registerName("indexForIndexPath:");
    if (MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sIdxForIP)) {
        int idx = ((int (*)(id, SEL, id))objc_msgSend)(self, sIdxForIP, indexPath);
        if (idx >= 0) return ((id (*)(id, SEL, int))objc_msgSend)(self, sel_registerName("specifierAtIndex:"), idx);
    }
    /* Direct deterministic fallback for iOS 2/3 (3 sections: [g0,auto], [g1,sharp,compat], [g2,fill,fit,stretch]) */
    int sec = MSG_INT(indexPath, sel_registerName("section"));
    int row = MSG_INT(indexPath, sel_registerName("row"));
    int flat = (sec == 0) ? (1 + row) : (sec == 1) ? (3 + row) : (sec == 2) ? (6 + row) : -1;
    id specs = get_ivar_id(self, "_specifiers", 0);
    if (specs && flat >= 0 && (unsigned int)flat < MSG_UINT(specs, sCount)) {
        return MSG_ID_UINT(specs, sObjAtIdx, (unsigned int)flat);
    }
    return NULL;
}

static void n31_picker_apply_check(id self, id cell, id indexPath) {
    if (!cell || !indexPath) return;
    id sp = n31_picker_spec_for_ip(self, indexPath);
    id mObj = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("N31ZoomMode")) : NULL;
    if (mObj) {
        id parentSp = MSG_ID(self, sel_registerName("specifier"));
        id bidObj = parentSp ? MSG_ID1(parentSp, sel_registerName("propertyForKey:"), nsstr("id")) : NULL;
        int curMode = n31_saved_mode_for_bid(bidObj);
        if (curMode == N31_SCALE_320X576) curMode = N31_SCALE_COMPAT;
        int rowMode = MSG_INT(mObj, sel_registerName("intValue"));
        int isSel = (rowMode == curMode) ? 1 : 0;
        SEL sSetChecked = sel_registerName("setChecked:");
        if (MSG_BOOL1(cell, sel_registerName("respondsToSelector:"), (id)sSetChecked)) {
            ((void (*)(id, SEL, BOOL))objc_msgSend)(cell, sSetChecked, isSel ? 1 : 0);
        }
        SEL sSetAcc = sel_registerName("setAccessoryType:");
        if (MSG_BOOL1(cell, sel_registerName("respondsToSelector:"), (id)sSetAcc)) {
            MSG_SET_INT(cell, sSetAcc, isSel ? 3 /* UITableViewCellAccessoryCheckmark */ : 0);
        }
    }
}

static id n31_picker_cell_for_row(id self, SEL _cmd, id tv, id indexPath) {
    typedef id (*SuperCellFn)(struct n31_super_call *, SEL, id, id);
    SuperCellFn fn = (SuperCellFn)dlsym((void *)-2, "objc_msgSendSuper");
    struct n31_super_call sup = { self, objc_getClass("PSListController") };
    id cell = fn ? fn(&sup, _cmd, tv, indexPath) : NULL;
    n31_picker_apply_check(self, cell, indexPath);
    return cell;
}

static void n31_picker_will_display_cell(id self, SEL _cmd, id tv, id cell, id indexPath) {
    (void)_cmd; (void)tv;
    n31_picker_apply_check(self, cell, indexPath);
}

static void n31_picker_did_select_row(id self, SEL _cmd, id tv, id indexPath) {
    (void)_cmd;
    id sp = n31_picker_spec_for_ip(self, indexPath);
    id mObj = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("N31ZoomMode")) : NULL;
    if (mObj) {
        id parentSp = MSG_ID(self, sel_registerName("specifier"));
        id bidObj = parentSp ? MSG_ID1(parentSp, sel_registerName("propertyForKey:"), nsstr("id")) : NULL;
        int rowMode = MSG_INT(mObj, sel_registerName("intValue"));
        n31_save_mode_for_bid(bidObj, rowMode);
    }
    ((void (*)(id, SEL, id, BOOL))objc_msgSend)(tv, sel_registerName("deselectRowAtIndexPath:animated:"), indexPath, 1);
    MSG_VOID(tv, sel_registerName("reloadData"));
}

/* iPhone OS 2.x legacy PreferencesTable (UITable) support for N31AppZoomPickerController */
static int n31_picker_cur_mode(id self) {
    id parentSp = MSG_ID(self, sel_registerName("specifier"));
    id bidObj = parentSp ? MSG_ID1(parentSp, sel_registerName("propertyForKey:"), nsstr("id")) : NULL;
    int curMode = n31_saved_mode_for_bid(bidObj);
    if (curMode == N31_SCALE_320X576) curMode = N31_SCALE_COMPAT;
    return curMode;
}

static int n31_picker_mode_for_group_row(int grp, int row) {
    if (grp == 0 && row == 0) return N31_SCALE_AUTO;
    if (grp == 1 && row == 0) return N31_SCALE_NATIVE;
    if (grp == 1 && row == 1) return N31_SCALE_COMPAT;
    if (grp == 2 && row == 0) return N31_SCALE_FILL;
    if (grp == 2 && row == 1) return N31_SCALE_FIT;
    if (grp == 2 && row == 2) return N31_SCALE_STRETCH;
    return -1;
}

static BOOL n31_picker_is_radio_group(id self, SEL _cmd, id tbl, int grp) {
    /* Return NO so iOS 2 PreferencesTable does NOT maintain 3 independent radio groups
     * (which caused two simultaneous checkmarks across Automatic and Scaled sections!).
     * We manage the single checkmark ourselves across all 3 sections. */
    (void)self; (void)_cmd; (void)tbl; (void)grp;
    return 0;
}

static BOOL n31_picker_is_row_checked(id self, SEL _cmd, id tbl, int row, int grp) {
    (void)_cmd; (void)tbl;
    int m = n31_picker_mode_for_group_row(grp, row);
    return (m >= 0 && m == n31_picker_cur_mode(self)) ? 1 : 0;
}

static void n31_picker_ios2_commit_mode(id self, int mode) {
    if (mode < 0) return;
    id parentSp = MSG_ID(self, sel_registerName("specifier"));
    id bidObj = parentSp ? MSG_ID1(parentSp, sel_registerName("propertyForKey:"), nsstr("id")) : NULL;
    n31_save_mode_for_bid(bidObj, mode);
    id tbl = get_ivar_id(self, "_table", 0);
    if (!tbl && MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sel_registerName("table")))
        tbl = MSG_ID(self, sel_registerName("table"));
    if (tbl) {
        SEL sSelRow = sel_registerName("selectRow:byExtendingSelection:withFade:");
        if (MSG_BOOL1(tbl, sel_registerName("respondsToSelector:"), (id)sSelRow))
            ((void (*)(id, SEL, int, BOOL, BOOL))objc_msgSend)(tbl, sSelRow, -1, 0, 1);
        SEL sReload = sel_registerName("reloadData");
        if (MSG_BOOL1(tbl, sel_registerName("respondsToSelector:"), (id)sReload))
            MSG_VOID(tbl, sReload);
    }
    ((void (*)(id, SEL, SEL, id, double))objc_msgSend)(
        self, sel_registerName("performSelector:withObject:afterDelay:"),
        sel_registerName("reloadSpecifiers"), NULL, 0.0);
}

static id n31_picker_ios2_cell_for_group_row(id self, SEL _cmd, id tbl, int row, int grp) {
    typedef id (*SuperCell2Fn)(struct n31_super_call *, SEL, id, int, int);
    SuperCell2Fn fn = (SuperCell2Fn)dlsym((void *)-2, "objc_msgSendSuper");
    struct n31_super_call sup = { self, objc_getClass("PSListController") };
    id cell = fn ? fn(&sup, _cmd, tbl, row, grp) : NULL;
    if (cell) {
        int m = n31_picker_mode_for_group_row(grp, row);
        if (m >= 0) {
            int isSel = (m == n31_picker_cur_mode(self)) ? 1 : 0;
            SEL sSetChecked = sel_registerName("setChecked:");
            if (MSG_BOOL1(cell, sel_registerName("respondsToSelector:"), (id)sSetChecked)) {
                ((void (*)(id, SEL, BOOL))objc_msgSend)(cell, sSetChecked, isSel ? 1 : 0);
            }
        }
    }
    return cell;
}

static void n31_picker_ios2_did_select(id self, SEL _cmd, id tbl, int row, int grp) {
    (void)_cmd; (void)tbl;
    int mode = n31_picker_mode_for_group_row(grp, row);
    n31_picker_ios2_commit_mode(self, mode);
}

static void n31_picker_ios2_sel_changed(id self, SEL _cmd, id notif) {
    (void)_cmd; (void)notif;
    id tbl = get_ivar_id(self, "_table", 0);
    if (!tbl && MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sel_registerName("table")))
        tbl = MSG_ID(self, sel_registerName("table"));
    if (!tbl) return;
    int row = MSG_INT(tbl, sel_registerName("selectedRow"));
    if (row < 0 || row == 0x7fffffff) return;
    int mode = -1;
    int grp = -1, grow = -1;
    SEL sGetGR = sel_registerName("getGroup:row:ofPreferencesTableRow:");
    if (MSG_BOOL1(tbl, sel_registerName("respondsToSelector:"), (id)sGetGR)) {
        if (((BOOL (*)(id, SEL, int *, int *, int))objc_msgSend)(tbl, sGetGR, &grp, &grow, row))
            mode = n31_picker_mode_for_group_row(grp, grow);
    }
    if (mode < 0) {
        SEL sSpecAt = sel_registerName("specifierAtIndex:");
        SEL sIdxForRow = sel_registerName("indexForRow:inGroup:");
        (void)sIdxForRow;
        if (MSG_BOOL1(self, sel_registerName("respondsToSelector:"), (id)sSpecAt)) {
            id sp = ((id (*)(id, SEL, int))objc_msgSend)(self, sSpecAt, row);
            id mObj = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("N31ZoomMode")) : NULL;
            if (mObj) mode = MSG_INT(mObj, sel_registerName("intValue"));
        }
    }
    if (mode >= 0)
        n31_picker_ios2_commit_mode(self, mode);
}

static void n31_scaling_view_will_appear(id self, SEL _cmd, BOOL animated) {
    typedef void (*SuperAppearFn)(struct n31_super_call *, SEL, BOOL);
    SuperAppearFn fn = (SuperAppearFn)dlsym((void *)-2, "objc_msgSendSuper");
    struct n31_super_call sup = { self, objc_getClass("PSListController") };
    if (fn) fn(&sup, _cmd, animated);
    if (get_ivar_id(self, "_specifiers", 0)) {
        MSG_VOID(self, sel_registerName("reloadSpecifiers"));
    }
}

static id n31_scaling_specifiers(id self, SEL _cmd) {
    (void)_cmd;
    id existing = get_ivar_id(self, "_specifiers", 0);
    if (existing) return existing;

    Class clsMA = objc_getClass("NSMutableArray");
    Class clsMS = objc_getClass("NSMutableSet");
    Class clsFM = objc_getClass("NSFileManager");
    Class clsSpec = objc_getClass("PSSpecifier");
    if (!clsMA || !clsMS || !clsFM || !clsSpec) return NULL;

    id arr = MSG_ID((id)clsMA, sel_registerName("array"));
    id thirdSpecs = MSG_ID((id)clsMA, sel_registerName("array"));
    id builtinSpecs = MSG_ID((id)clsMA, sel_registerName("array"));
    id seen = MSG_ID((id)clsMS, sel_registerName("set"));
    id fm = MSG_ID((id)clsFM, sel_registerName("defaultManager"));
    id visibleSB = n31_load_visible_sb_apps();

    /* 1. Scan Third Party Apps (/var/mobile/Applications & /var/containers/Bundle/Application) */
    n31_scan_container_apps(fm, nsstr("/var/mobile/Applications"), thirdSpecs, seen);
    n31_scan_container_apps(fm, nsstr("/var/containers/Bundle/Application"), thirdSpecs, seen);
    ((void (*)(id, SEL, int (*)(id, id, void *), void *))objc_msgSend)(
        thirdSpecs, sel_registerName("sortUsingFunction:context:"), n31_compare_specifiers, NULL);

    /* Section 1 (Top): Third Party Apps (only shown when at least one 3rd-party app is installed) */
    unsigned int thirdCount = MSG_UINT(thirdSpecs, sCount);
    if (thirdCount > 0) {
        id thirdGrp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
            (id)clsSpec,
            sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
            nsstr("Third Party Apps"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
        if (thirdGrp) MSG_VOID1(arr, sel_registerName("addObject:"), thirdGrp);
        for (unsigned int i = 0; i < thirdCount; i++) {
            id sp = MSG_ID_UINT(thirdSpecs, sObjAtIdx, i);
            if (sp) {
                MSG_VOID1(sp, sel_registerName("setTarget:"), self);
                MSG_VOID1(arr, sel_registerName("addObject:"), sp);
            }
        }
    }

    /* 2. Scan Built-in Apps (/Applications, excluding apps hidden from SpringBoard) */
    id sysDir = nsstr("/Applications");
    id sysList = MSG_ID2(fm, sel_registerName("contentsOfDirectoryAtPath:error:"), sysDir, NULL);
    if (sysList) {
        unsigned int n = MSG_UINT(sysList, sCount);
        for (unsigned int i = 0; i < n; i++) {
            id entry = MSG_ID_UINT(sysList, sObjAtIdx, i);
            const char *es = entry ? MSG_CSTR(entry, sel_registerName("UTF8String")) : NULL;
            if (es && strstr(es, ".app")) {
                id full = MSG_ID1(sysDir, sel_registerName("stringByAppendingPathComponent:"), entry);
                add_app_specifier_from_bundle(builtinSpecs, full, seen, visibleSB, 1);
            }
        }
    }
    ((void (*)(id, SEL, int (*)(id, id, void *), void *))objc_msgSend)(
        builtinSpecs, sel_registerName("sortUsingFunction:context:"), n31_compare_specifiers, NULL);

    /* Section 2: Built-in Apps */
    id builtinGrp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Built-in Apps"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (builtinGrp) {
        MSG_VOID2(builtinGrp, sel_registerName("setProperty:forKey:"),
                  nsstr("Changes take effect the next time an app is launched."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), builtinGrp);
    }
    unsigned int builtinCount = MSG_UINT(builtinSpecs, sCount);
    for (unsigned int i = 0; i < builtinCount; i++) {
        id sp = MSG_ID_UINT(builtinSpecs, sObjAtIdx, i);
        if (sp) {
            MSG_VOID1(sp, sel_registerName("setTarget:"), self);
            MSG_VOID1(arr, sel_registerName("addObject:"), sp);
        }
    }

    id retained = MSG_ID(arr, sel_registerName("retain"));
    set_ivar_id(self, "_specifiers", retained);
    return retained;
}

/* ---------------------------------------------------------------------------
 * Runtime CPU speed control, Settings > Advanced > Performance.
 *
 * The channel is the kern.n31_cpu sysctl: reading returns "mhz=342 dvfs=0
 * high=1", writing "<mhz>" or "dvfs=<0|1>" applies it immediately with no
 * reboot. The kernel refuses a frequency it cannot re-lock and stays at stock,
 * so a refused row simply keeps its old checkmark.
 * ------------------------------------------------------------------------- */
static int n31_cpu_write(const char *what) {
    static int (*fn_sysctlbyname)(const char *, void *, size_t *, void *, size_t) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_sysctlbyname = (int (*)(const char *, void *, size_t *, void *, size_t))dlsym((void *)-2, "sysctlbyname");
    }
    if (!fn_sysctlbyname || !what || !what[0]) return -1;
    size_t len = 0;
    while (what[len]) len++;
    return fn_sysctlbyname("kern.n31_cpu", NULL, NULL, (void *)what, len);
}

static int n31_cpu_field(const char *key) {
    static int (*fn_sysctlbyname)(const char *, void *, size_t *, void *, size_t) = NULL;
    static int resolved = 0;
    char buf[64];
    size_t len = sizeof(buf) - 1;
    const char *p;
    int v = -1;

    if (!resolved) {
        resolved = 1;
        fn_sysctlbyname = (int (*)(const char *, void *, size_t *, void *, size_t))dlsym((void *)-2, "sysctlbyname");
    }
    if (!fn_sysctlbyname) return -1;
    buf[0] = '\0';
    if (fn_sysctlbyname("kern.n31_cpu", buf, &len, NULL, 0) != 0) return -1;
    if (len >= sizeof(buf)) len = sizeof(buf) - 1;
    buf[len] = '\0';
    p = strstr(buf, key);
    if (!p) return -1;
    p += strlen(key);
    if (*p != '=') return -1;
    p++;
    v = 0;
    while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
    return v;
}

static int n31_cpu_current(void) { return n31_cpu_field("mhz"); }
static int n31_cpu_dvfs_on(void)  { return n31_cpu_field("dvfs") > 0 ? 1 : 0; }

static int n31_cpu_mhz_for_row(int grp, int row) {
    if (grp != 0) return -1;
    if (row == 0) return 342;
    if (row == 1) return 532;
    if (row == 2) return 684;
    return -1;
}

static id n31_cpu_make_row(Class clsSpec, const char *title, int mhz) {
    id sp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr(title), NULL, NULL, NULL, NULL, 3 /* PSListItemCell */, NULL);
    if (sp) MSG_VOID2(sp, sel_registerName("setProperty:forKey:"), nsnum_int(mhz), nsstr("N31CpuMhz"));
    return sp;
}

static id n31_cpu_specifiers(id self, SEL _cmd) {
    (void)_cmd;
    id existing = get_ivar_id(self, "_specifiers", 0);
    if (existing) return existing;
    Class clsMA = objc_getClass("NSMutableArray");
    Class clsSpec = objc_getClass("PSSpecifier");
    if (!clsMA || !clsSpec) return NULL;
    id arr = MSG_ID((id)clsMA, sel_registerName("array"));

    id grp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("CPU Speed"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (grp) {
        MSG_VOID2(grp, sel_registerName("setProperty:forKey:"),
                  nsstr("Applied instantly, no reboot. 532 and 684 MHz are faster but can"
                        " panic some units; a panic simply reboots into nanoOS."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), grp);
    }
    id r1 = n31_cpu_make_row(clsSpec, "Stock (342 MHz)", 342);
    id r2 = n31_cpu_make_row(clsSpec, "Overclock (532 MHz)", 532);
    id r3 = n31_cpu_make_row(clsSpec, "Maximum (684 MHz)", 684);
    if (r1) MSG_VOID1(arr, sel_registerName("addObject:"), r1);
    if (r2) MSG_VOID1(arr, sel_registerName("addObject:"), r2);
    if (r3) MSG_VOID1(arr, sel_registerName("addObject:"), r3);

    id retained = MSG_ID(arr, sel_registerName("retain"));
    set_ivar_id(self, "_specifiers", retained);
    return retained;
}

static void n31_cpu_apply_check(id self, id cell, id indexPath) {
    if (!cell || !indexPath) return;
    id sp = n31_picker_spec_for_ip(self, indexPath);
    id mObj = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("N31CpuMhz")) : NULL;
    if (!mObj) return;
    int cur = n31_cpu_current();
    int rowMhz = MSG_INT(mObj, sel_registerName("intValue"));
    int isSel = (cur > 0 && cur == rowMhz) ? 1 : 0;
    SEL sSetChecked = sel_registerName("setChecked:");
    if (MSG_BOOL1(cell, sel_registerName("respondsToSelector:"), (id)sSetChecked))
        ((void (*)(id, SEL, BOOL))objc_msgSend)(cell, sSetChecked, isSel ? 1 : 0);
    SEL sSetAcc = sel_registerName("setAccessoryType:");
    if (MSG_BOOL1(cell, sel_registerName("respondsToSelector:"), (id)sSetAcc))
        MSG_SET_INT(cell, sSetAcc, isSel ? 3 /* UITableViewCellAccessoryCheckmark */ : 0);
}

static id n31_cpu_cell_for_row(id self, SEL _cmd, id tv, id indexPath) {
    typedef id (*SuperCellFn)(struct n31_super_call *, SEL, id, id);
    SuperCellFn fn = (SuperCellFn)dlsym((void *)-2, "objc_msgSendSuper");
    struct n31_super_call sup = { self, objc_getClass("PSListController") };
    id cell = fn ? fn(&sup, _cmd, tv, indexPath) : NULL;
    n31_cpu_apply_check(self, cell, indexPath);
    return cell;
}

static void n31_cpu_will_display_cell(id self, SEL _cmd, id tv, id cell, id indexPath) {
    (void)_cmd; (void)tv;
    n31_cpu_apply_check(self, cell, indexPath);
}

static void n31_cpu_apply_mhz(int mhz) {
    char num[8];
    int k = 0;
    char tmp[8];
    int t = 0;
    if (mhz <= 0) return;
    do { tmp[t++] = (char)('0' + (mhz % 10)); mhz /= 10; } while (mhz && t < 8);
    while (t > 0 && k < 7) num[k++] = tmp[--t];
    num[k] = '\0';
    n31_cpu_write(num);
}

static void n31_cpu_did_select_row(id self, SEL _cmd, id tv, id indexPath) {
    (void)_cmd;
    id sp = n31_picker_spec_for_ip(self, indexPath);
    id mObj = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("N31CpuMhz")) : NULL;
    if (mObj) n31_cpu_apply_mhz(MSG_INT(mObj, sel_registerName("intValue")));
    ((void (*)(id, SEL, id, BOOL))objc_msgSend)(tv, sel_registerName("deselectRowAtIndexPath:animated:"), indexPath, 1);
    MSG_VOID(tv, sel_registerName("reloadData"));
}

static BOOL n31_cpu_is_radio_group(id self, SEL _cmd, id tbl, int grp) {
    (void)self; (void)_cmd; (void)tbl;
    return (grp == 0) ? 1 : 0;   /* let iPhone OS 2 draw the single checkmark itself */
}

static BOOL n31_cpu_is_row_checked(id self, SEL _cmd, id tbl, int row, int grp) {
    (void)self; (void)_cmd; (void)tbl;
    int m = n31_cpu_mhz_for_row(grp, row);
    int cur = n31_cpu_current();
    return (m > 0 && m == cur) ? 1 : 0;
}

static void n31_cpu_ios2_did_select(id self, SEL _cmd, id tbl, int row, int grp) {
    (void)self; (void)_cmd; (void)tbl;
    n31_cpu_apply_mhz(n31_cpu_mhz_for_row(grp, row));
}

static id n31_get_auto_dvfs(id self, SEL _cmd, id spec) {
    (void)self; (void)_cmd; (void)spec;
    return nsnum_int(n31_cpu_dvfs_on() ? 1 : 0);
}

static void n31_set_auto_dvfs(id self, SEL _cmd, id value, id spec) {
    (void)self; (void)_cmd; (void)spec;
    if (!value) return;
    /* The kernel refuses the governor at stock 342 MHz (there is no lower
     * divider to drop to), in which case the switch reverts on the next reload. */
    if (MSG_INT(value, sel_registerName("intValue")))
        n31_cpu_write("dvfs=1");
    else
        n31_cpu_write("dvfs=0");
}

static id n31_advanced_specifiers(id self, SEL _cmd) {
    (void)_cmd;
    id existing = get_ivar_id(self, "_specifiers", 0);
    if (existing) return existing;
    Class clsMA = objc_getClass("NSMutableArray");
    Class clsSpec = objc_getClass("PSSpecifier");
    if (!clsMA || !clsSpec) return NULL;
    id arr = MSG_ID((id)clsMA, sel_registerName("array"));

    /* Performance first: the CPU knobs are the reason anyone opens this pane. */
    id perfGrp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Performance"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (perfGrp) {
        MSG_VOID2(perfGrp, sel_registerName("setProperty:forKey:"),
                  nsstr("CPU speed applies instantly. Auto DVFS holds the CPU low when the"
                        " screen is idle and boosts on touch (needs an overclock speed)."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), perfGrp);
    }
    id cpuLink = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("CPU Speed"), self, NULL, NULL,
        objc_getClass("N31CpuSpeedController"), 1 /* PSLinkCell */, NULL);
    if (cpuLink) {
        MSG_VOID2(cpuLink, sel_registerName("setProperty:forKey:"), nsstr("N31_CPU_SPEED"), nsstr("id"));
        MSG_VOID1(arr, sel_registerName("addObject:"), cpuLink);
    }
    id dvfsSw = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Auto DVFS"), self,
        sel_registerName("setAutoDvfs:forSpecifier:"),
        sel_registerName("getAutoDvfsForSpecifier:"),
        NULL, 6 /* PSSwitchCell */, NULL);
    if (dvfsSw) {
        MSG_VOID2(dvfsSw, sel_registerName("setProperty:forKey:"), nsstr("N31_AUTO_DVFS"), nsstr("id"));
        MSG_VOID1(arr, sel_registerName("addObject:"), dvfsSw);
    }

    id grp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Lock Screen"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (grp) {
        MSG_VOID2(grp, sel_registerName("setProperty:forKey:"),
                  nsstr("Skip the Slide to Unlock screen when waking or booting."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), grp);
    }
    id lockSw = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Skip Lock"), self,
        sel_registerName("setDisableLockScreen:forSpecifier:"),
        sel_registerName("getDisableLockScreenForSpecifier:"),
        NULL, 6 /* PSSwitchCell */, NULL);
    if (lockSw) {
        MSG_VOID2(lockSw, sel_registerName("setProperty:forKey:"), nsstr("N31_DISABLE_LOCK_SCREEN"), nsstr("id"));
        MSG_VOID1(arr, sel_registerName("addObject:"), lockSw);
    }

    id ssGrp = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Status Bar"), NULL, NULL, NULL, NULL, 0 /* PSGroupCell */, NULL);
    if (ssGrp) {
        MSG_VOID2(ssGrp, sel_registerName("setProperty:forKey:"),
                  nsstr("Always display 9:41 and 100% battery (not charging)."),
                  nsstr("footerText"));
        MSG_VOID1(arr, sel_registerName("addObject:"), ssGrp);
    }
    id ssSw = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
        (id)clsSpec,
        sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
        nsstr("Screenshot"), self,
        sel_registerName("setScreenshotMode:forSpecifier:"),
        sel_registerName("getScreenshotModeForSpecifier:"),
        NULL, 6 /* PSSwitchCell */, NULL);
    if (ssSw) {
        MSG_VOID2(ssSw, sel_registerName("setProperty:forKey:"), nsstr("N31_SCREENSHOT_MODE"), nsstr("id"));
        MSG_VOID1(arr, sel_registerName("addObject:"), ssSw);
    }

    id retained = MSG_ID(arr, sel_registerName("retain"));
    set_ivar_id(self, "_specifiers", retained);
    return retained;
}

static void register_app_scaling_controller(void) {
    Class superCls = objc_getClass("PSListController");
    if (superCls && !objc_getClass("N31CpuSpeedController")) {
        Class ccls = objc_allocateClassPair(superCls, "N31CpuSpeedController", 0);
        if (ccls) {
            class_addMethod(ccls, sel_registerName("specifiers"), (IMP)n31_cpu_specifiers, "@@:");
            class_addMethod(ccls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)n31_cpu_cell_for_row, "@@:@@");
            class_addMethod(ccls, sel_registerName("tableView:willDisplayCell:forRowAtIndexPath:"), (IMP)n31_cpu_will_display_cell, "v@:@@@");
            class_addMethod(ccls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)n31_cpu_did_select_row, "v@:@@");
            class_addMethod(ccls, sel_registerName("preferencesTable:isRadioGroup:"), (IMP)n31_cpu_is_radio_group, "c@:@i");
            class_addMethod(ccls, sel_registerName("preferencesTable:isRow:checkedInRadioGroup:"), (IMP)n31_cpu_is_row_checked, "c@:@ii");
            class_addMethod(ccls, sel_registerName("preferencesTable:didSelectRow:inGroup:"), (IMP)n31_cpu_ios2_did_select, "v@:@ii");
            objc_registerClassPair(ccls);
        }
    }
    if (superCls && !objc_getClass("N31AppZoomPickerController")) {
        Class pcls = objc_allocateClassPair(superCls, "N31AppZoomPickerController", 0);
        if (pcls) {
            class_addMethod(pcls, sel_registerName("specifiers"), (IMP)n31_picker_specifiers, "@@:");
            class_addMethod(pcls, sel_registerName("tableView:cellForRowAtIndexPath:"), (IMP)n31_picker_cell_for_row, "@@:@@");
            class_addMethod(pcls, sel_registerName("tableView:willDisplayCell:forRowAtIndexPath:"), (IMP)n31_picker_will_display_cell, "v@:@@@");
            class_addMethod(pcls, sel_registerName("tableView:didSelectRowAtIndexPath:"), (IMP)n31_picker_did_select_row, "v@:@@");
            class_addMethod(pcls, sel_registerName("preferencesTable:isRadioGroup:"), (IMP)n31_picker_is_radio_group, "c@:@i");
            class_addMethod(pcls, sel_registerName("preferencesTable:isRow:checkedInRadioGroup:"), (IMP)n31_picker_is_row_checked, "c@:@ii");
            class_addMethod(pcls, sel_registerName("preferencesTable:cellForRow:inGroup:"), (IMP)n31_picker_ios2_cell_for_group_row, "@@:@ii");
            class_addMethod(pcls, sel_registerName("preferencesTable:didSelectRow:inGroup:"), (IMP)n31_picker_ios2_did_select, "v@:@ii");
            class_addMethod(pcls, sel_registerName("tableSelectionDidChange:"), (IMP)n31_picker_ios2_sel_changed, "v@:@");
            objc_registerClassPair(pcls);
        }
    }
    if (superCls && !objc_getClass("N31AppScalingController")) {
        Class cls = objc_allocateClassPair(superCls, "N31AppScalingController", 0);
        if (cls) {
            class_addMethod(cls, sel_registerName("specifiers"), (IMP)n31_scaling_specifiers, "@@:");
            class_addMethod(cls, sel_registerName("viewWillAppear:"), (IMP)n31_scaling_view_will_appear, "v@:c");
            class_addMethod(cls, sel_registerName("getScaleForSpecifier:"), (IMP)n31_scaling_get_val, "@@:@");
            class_addMethod(cls, sel_registerName("setScale:forSpecifier:"), (IMP)n31_scaling_set_val, "v@:@@");
            objc_registerClassPair(cls);
        }
    }
    if (superCls && !objc_getClass("N31AdvancedController")) {
        Class acls = objc_allocateClassPair(superCls, "N31AdvancedController", 0);
        if (acls) {
            class_addMethod(acls, sel_registerName("specifiers"), (IMP)n31_advanced_specifiers, "@@:");
            class_addMethod(acls, sel_registerName("getDisableLockScreenForSpecifier:"), (IMP)n31_get_disable_lock_screen, "@@:@");
            class_addMethod(acls, sel_registerName("setDisableLockScreen:forSpecifier:"), (IMP)n31_set_disable_lock_screen, "v@:@@");
            class_addMethod(acls, sel_registerName("getScreenshotModeForSpecifier:"), (IMP)n31_get_screenshot_mode, "@@:@");
            class_addMethod(acls, sel_registerName("setScreenshotMode:forSpecifier:"), (IMP)n31_set_screenshot_mode, "v@:@@");
            class_addMethod(acls, sel_registerName("getAutoDvfsForSpecifier:"), (IMP)n31_get_auto_dvfs, "@@:@");
            class_addMethod(acls, sel_registerName("setAutoDvfs:forSpecifier:"), (IMP)n31_set_auto_dvfs, "v@:@@");
            objc_registerClassPair(acls);
        }
    }
}

static id hook_prefs_specifiers(id self, SEL _cmd) {
    id specs = gOrigPrefsSpecifiers ? ((id (*)(id, SEL))gOrigPrefsSpecifiers)(self, _cmd) : NULL;
    if (!specs) return specs;
    /* Check if already injected */
    unsigned int n = MSG_UINT(specs, sCount);
    for (unsigned int i = 0; i < n; i++) {
        id sp = MSG_ID_UINT(specs, sObjAtIdx, i);
        id ident = sp ? MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("id")) : NULL;
        const char *cs = ident ? MSG_CSTR(ident, sel_registerName("UTF8String")) : NULL;
        if (cs && strcmp(cs, "N31_APP_SCALING") == 0) return specs;
    }
    register_app_scaling_controller();
    Class clsSpec = objc_getClass("PSSpecifier");
    Class clsDetail = objc_getClass("N31AppScalingController");
    Class clsAdv = objc_getClass("N31AdvancedController");
    if (clsSpec && clsDetail && is_kind_of(specs, "NSMutableArray")) {
        /* 1. Insert "Zoom" right after Display / Brightness & Wallpaper */
        int displayIdx = -1;
        int generalIdx = -1;
        for (unsigned int i = 0; i < n; i++) {
            id sp = MSG_ID_UINT(specs, sObjAtIdx, i);
            if (!sp) continue;
            id ident = MSG_ID1(sp, sel_registerName("propertyForKey:"), nsstr("id"));
            const char *ids = ident ? MSG_CSTR(ident, sel_registerName("UTF8String")) : NULL;
            id nm = MSG_ID(sp, sel_registerName("name"));
            const char *nms = nm ? MSG_CSTR(nm, sel_registerName("UTF8String")) : NULL;
            if ((ids && (strcmp(ids, "DISPLAY") == 0 || strcmp(ids, "DISPLAY_AND_BRIGHTNESS") == 0 ||
                         strcmp(ids, "BRIGHTNESS") == 0 || strcmp(ids, "Wallpaper") == 0 ||
                         strcmp(ids, "WALLPAPER") == 0 || strcmp(ids, "BRIGHTNESS_AND_WALLPAPER") == 0)) ||
                (nms && (strstr(nms, "Brightness") != NULL || strstr(nms, "Display") != NULL))) {
                displayIdx = (int)i;
            }
            if ((ids && strcmp(ids, "General") == 0) || (nms && strcmp(nms, "General") == 0)) {
                generalIdx = (int)i;
            }
        }
        id link = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
            (id)clsSpec,
            sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
            nsstr("Zoom"), self, NULL, NULL, clsDetail, 1 /* PSLinkCell */, NULL);
        if (link) {
            MSG_VOID2(link, sel_registerName("setProperty:forKey:"), nsstr("N31_APP_SCALING"), nsstr("id"));
            id icon = n31_make_settings_icon(0);
            if (icon) MSG_VOID2(link, sel_registerName("setProperty:forKey:"), icon, nsstr("iconImage"));
            int insertAt = (displayIdx >= 0) ? (displayIdx + 1) : ((generalIdx >= 0) ? (generalIdx + 1) : -1);
            if (insertAt >= 0 && insertAt <= (int)MSG_UINT(specs, sCount)) {
                ((void (*)(id, SEL, id, unsigned int))objc_msgSend)(
                    specs, sel_registerName("insertObject:atIndex:"), link, (unsigned int)insertAt);
            } else {
                MSG_VOID1(specs, sel_registerName("addObject:"), link);
            }
        }

        /* 2. Append "Advanced" section at bottom of Settings */
        if (clsAdv) {
            id advGrp = MSG_ID((id)clsSpec, sel_registerName("emptyGroupSpecifier"));
            if (advGrp) MSG_VOID1(specs, sel_registerName("addObject:"), advGrp);
            id advLink = ((id (*)(id, SEL, id, id, SEL, SEL, Class, int, Class))objc_msgSend)(
                (id)clsSpec,
                sel_registerName("preferenceSpecifierNamed:target:set:get:detail:cell:edit:"),
                nsstr("Advanced"), self, NULL, NULL, clsAdv, 1 /* PSLinkCell */, NULL);
            if (advLink) {
                MSG_VOID2(advLink, sel_registerName("setProperty:forKey:"), nsstr("N31_ADVANCED"), nsstr("id"));
                id advIcon = n31_make_settings_icon(1);
                if (advIcon) MSG_VOID2(advLink, sel_registerName("setProperty:forKey:"), advIcon, nsstr("iconImage"));
                MSG_VOID1(specs, sel_registerName("addObject:"), advLink);
            }
        }
    }
    return specs;
}

static IMP gOrigAppInit = NULL;
static int gDidSetup = 0;

static CGRect hook_screen_bounds_240(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    CGRect r = { { 0.0f, 0.0f }, { gRealW, gRealH } };
    return r;
}

static CGRect hook_screen_appframe_240(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    CGRect r = { { 0.0f, 20.0f }, { gRealW, gRealH - 20.0f } };
    return r;
}

/* ============================================================================
 * 6b. iOS 7.1.2 (SBLockScreenManager / backboardd) N31 Adaptations
 *     Cleanly bypasses absent iPhone baseband/imagent/locationd/lockdownd IPC
 *     stalls and enforces 3-row spacing on SBRootIconListView (240x432).
 * ============================================================================ */
static IMP gOrigIOS7LockUI = NULL;
static IMP gOrigIOS7IsUILocked = NULL;
static IMP gOrigIOS7DevPasscodeLocked = NULL;
static IMP gOrigIOS7DevPasscodeOrBlocked = NULL;
static IMP gOrigIOS7DevHasPasscode = NULL;
static IMP gOrigSBFDevPasscodeLocked = NULL;
static IMP gOrigSBFDevPasscodeOrBlocked = NULL;
static IMP gOrigSBFDevHasPasscode = NULL;
static IMP gOrigSBFUserAuthHasPasscode = NULL;
static IMP gOrigSBFUserAuthIsAuth = NULL;
static IMP gOrigSBFUserAuthIsAuthCached = NULL;
static IMP gOrigIOS7RootTopInset = NULL;
static IMP gOrigIOS7RootBotInset = NULL;

static int hook_ios7_lockdown_state(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 3; /* Activated */
}
static BOOL hook_ios7_bricked_device(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 0;
}
static void hook_ios7_setup_activation_state(id self, SEL _cmd) {
    (void)_cmd;
    typedef void *(*fn_get_iv_t)(Class, const char *);
    typedef long (*fn_iv_off_t)(void *);
    fn_get_iv_t fn_get_iv = (fn_get_iv_t)dlsym((void *)-2, "class_getInstanceVariable");
    fn_iv_off_t fn_iv_off = (fn_iv_off_t)dlsym((void *)-2, "ivar_getOffset");
    void *iv = fn_get_iv ? fn_get_iv(object_getClass(self), "_state") : NULL;
    int off = (iv && fn_iv_off) ? (int)fn_iv_off(iv) : 4;
    if (off >= 4 && off < 128)
        *(int *)((uint8_t *)self + off) = 3;
}
static int gHasSBMainWorkspace = 0;
static int gN31MainWorkspaceStarted = 0;
static IMP gOrigSBMainWorkspaceStart = NULL;
static IMP gOrigMCPrivXPC = NULL;
static IMP gOrigMCPubXPC = NULL;
static int gMCPrivXPCOnce = 0;
static int gMCPubXPCOnce = 0;

static void hook_ios9_mc_priv_xpc(id self, SEL _cmd) {
    /* On N31 (64 MiB DRAM), profiled is pruned; allow one XPC attempt so any
     * errorHandler runs cleanly, then suppress infinite reconnect loops. */
    if (gMCPrivXPCOnce++) return;
    if (gOrigMCPrivXPC) ((void (*)(id, SEL))gOrigMCPrivXPC)(self, _cmd);
}

static void hook_ios9_mc_pub_xpc(id self, SEL _cmd) {
    if (gMCPubXPCOnce++) return;
    if (gOrigMCPubXPC) ((void (*)(id, SEL))gOrigMCPubXPC)(self, _cmd);
}

static BOOL hook_ios9_setup_mgr_no(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 0; /* Setup bypassed; avoid blocking on pruned datamigrator XPC */
}

static id hook_ios9_ml3_shared_nil(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return NULL; /* medialibraryd is pruned on 64 MiB N31; avoid MediaLibrary.sqlitedb crash in SpringBoard */
}

static id hook_ios9_uns_nil(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return NULL; /* Avoid 30s synchronous XPC stall in UNSNotificationScheduler on pruned daemons */
}

static IMP gOrigIOS9SBDidFinish = NULL;
static IMP gOrigIOS9SBDidFinishOpts = NULL;

static void n31_console_log(const char *msg) {
    if (!msg) return;
    int (*fn_open)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
    long (*fn_write)(int, const void *, size_t) = (long (*)(int, const void *, size_t))dlsym((void *)-2, "write");
    int (*fn_close)(int) = (int (*)(int))dlsym((void *)-2, "close");
    if (!fn_open || !fn_write || !fn_close) return;
    int fd = fn_open("/dev/console", 1 /* O_WRONLY */, 0);
    if (fd >= 0) {
        size_t len = 0;
        while (msg[len]) len++;
        (void)fn_write(fd, msg, len);
        fn_close(fd);
    }
}

static void n31_ios9_notify_finish_booting(const char *src) {
    /* Notify backboardd's BKSystemAppSentinel that SpringBoard finished booting so
     * PUIProgressWindow (level 2999) is dismissed cleanly on iOS 9/10, and wake/undim
     * the screen immediately (in case long 64 MiB boot exceeded the 60s idle dim timer). */
    static int sent = 0;
    if (sent) return;
    sent = 1;
    n31_console_log(src ? src : "N31UI: iOS9/10 finishBooting\n");
    typedef id (*fn_get_bks)(void);
    fn_get_bks p_get = (fn_get_bks)dlsym((void *)-2, "FBGetBKSSystemApplication");
    id bks = p_get ? p_get() : NULL;
    if (bks) {
        SEL s_fin = sel_registerName("finishBooting");
        if (MSG_BOOL1(bks, sel_registerName("respondsToSelector:"), (id)s_fin))
            MSG_VOID(bks, s_fin);
    }
    /* Wake/undim display immediately so the Lock Screen or Home Screen appears bright */
    Class clsBL = objc_getClass("SBBacklightController");
    if (clsBL) {
        id bl = MSG_ID((id)clsBL, sel_registerName("sharedInstanceIfExists"));
        if (!bl) bl = MSG_ID((id)clsBL, sel_registerName("sharedInstance"));
        if (bl) {
            SEL s_on = sel_registerName("turnOnScreenFullyWithBacklightSource:");
            if (MSG_BOOL1(bl, sel_registerName("respondsToSelector:"), (id)s_on))
                ((void (*)(id, SEL, int))objc_msgSend)(bl, s_on, 0);
            SEL s_rst = sel_registerName("resetLockScreenIdleTimer");
            if (MSG_BOOL1(bl, sel_registerName("respondsToSelector:"), (id)s_rst))
                MSG_VOID(bl, s_rst);
        }
    }
    Class clsUA = objc_getClass("SBUserAgent");
    if (clsUA) {
        id ua = MSG_ID((id)clsUA, sel_registerName("sharedUserAgent"));
        if (ua) {
            SEL s_undim = sel_registerName("undimScreen");
            if (MSG_BOOL1(ua, sel_registerName("respondsToSelector:"), (id)s_undim))
                MSG_VOID(ua, s_undim);
        }
    }
}

static void hook_ios9_sb_did_finish(id self, SEL _cmd, id app) {
    if (gOrigIOS9SBDidFinish) ((void (*)(id, SEL, id))gOrigIOS9SBDidFinish)(self, _cmd, app);
    n31_ios9_notify_finish_booting("N31UI: iOS9/10 applicationDidFinishLaunching -> finishBooting + wake\n");
}

static BOOL hook_ios9_sb_did_finish_opts(id self, SEL _cmd, id app, id opts) {
    BOOL ok = gOrigIOS9SBDidFinishOpts ? ((BOOL (*)(id, SEL, id, id))gOrigIOS9SBDidFinishOpts)(self, _cmd, app, opts) : 1;
    n31_ios9_notify_finish_booting("N31UI: iOS9/10 didFinishLaunchingWithOptions -> finishBooting + wake\n");
    return ok;
}

static void hook_ios9_main_workspace_start(id self, SEL _cmd) {
    n31_console_log("N31UI: iOS9/10 SBMainWorkspace start enter\n");
    if (gOrigSBMainWorkspaceStart) ((void (*)(id, SEL))gOrigSBMainWorkspaceStart)(self, _cmd);
    n31_console_log("N31UI: iOS9/10 SBMainWorkspace start done\n");
    if (n31_dont_lock_ever()) {
        Class clsLSM = objc_getClass("SBLockScreenManager");
        if (clsLSM) {
            id lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstanceIfExists"));
            if (!lsm) lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstance"));
            if (lsm) {
                SEL selUnlock = sel_registerName("unlockUIFromSource:withOptions:");
                ((void (*)(id, SEL, int, id))objc_msgSend)(lsm, selUnlock, 0, NULL);
            }
        }
    }
    gN31MainWorkspaceStarted = 1;
}

static IMP gOrigIOS7TurnOnScreen = NULL;
static void n31_ios7_auto_unlock_if_skip(void) {
    if (!n31_dont_lock_ever()) return;
    Class clsLSM = objc_getClass("SBLockScreenManager");
    if (!clsLSM) return;
    id lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstanceIfExists"));
    if (!lsm) lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstance"));
    if (!lsm) return;
    SEL selUnlock = sel_registerName("unlockUIFromSource:withOptions:");
    if (MSG_BOOL1(lsm, sel_registerName("respondsToSelector:"), (id)selUnlock))
        ((void (*)(id, SEL, int, id))objc_msgSend)(lsm, selUnlock, 0, NULL);
}

static void hook_ios7_turn_on_screen(id self, SEL _cmd, int src) {
    if (gOrigIOS7TurnOnScreen) ((void (*)(id, SEL, int))gOrigIOS7TurnOnScreen)(self, _cmd, src);
    if (n31_dont_lock_ever() && (!gHasSBMainWorkspace || gN31MainWorkspaceStarted))
        n31_ios7_auto_unlock_if_skip();
}

static void hook_ios7_lock_ui(id self, SEL _cmd, int src, id opts) {
    /* Let Power-button lock run normally so display turns OFF cleanly; on wake
     * hook_ios7_turn_on_screen immediately unlocks without Slide to Unlock! */
    if (gOrigIOS7LockUI) ((void (*)(id, SEL, int, id))gOrigIOS7LockUI)(self, _cmd, src, opts);
}
static BOOL hook_ios7_is_ui_locked(id self, SEL _cmd) {
    return gOrigIOS7IsUILocked ? ((BOOL (*)(id, SEL))gOrigIOS7IsUILocked)(self, _cmd) : 0;
}
static BOOL hook_ios7_dev_passcode_locked(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigIOS7DevPasscodeLocked ? ((BOOL (*)(id, SEL))gOrigIOS7DevPasscodeLocked)(self, _cmd) : 0;
}
static BOOL hook_ios7_dev_passcode_or_blocked(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigIOS7DevPasscodeOrBlocked ? ((BOOL (*)(id, SEL))gOrigIOS7DevPasscodeOrBlocked)(self, _cmd) : 0;
}
static BOOL hook_ios7_dev_has_passcode(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigIOS7DevHasPasscode ? ((BOOL (*)(id, SEL))gOrigIOS7DevHasPasscode)(self, _cmd) : 0;
}
static BOOL hook_sbf_dev_passcode_locked(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigSBFDevPasscodeLocked ? ((BOOL (*)(id, SEL))gOrigSBFDevPasscodeLocked)(self, _cmd) : 0;
}
static BOOL hook_sbf_dev_passcode_or_blocked(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigSBFDevPasscodeOrBlocked ? ((BOOL (*)(id, SEL))gOrigSBFDevPasscodeOrBlocked)(self, _cmd) : 0;
}
static BOOL hook_sbf_dev_has_passcode(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigSBFDevHasPasscode ? ((BOOL (*)(id, SEL))gOrigSBFDevHasPasscode)(self, _cmd) : 0;
}
static BOOL hook_sbf_userauth_has_passcode(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 0;
    return gOrigSBFUserAuthHasPasscode ? ((BOOL (*)(id, SEL))gOrigSBFUserAuthHasPasscode)(self, _cmd) : 0;
}
static BOOL hook_sbf_userauth_is_auth(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 1;
    return gOrigSBFUserAuthIsAuth ? ((BOOL (*)(id, SEL))gOrigSBFUserAuthIsAuth)(self, _cmd) : 1;
}
static BOOL hook_sbf_userauth_is_auth_cached(id self, SEL _cmd) {
    if (n31_dont_lock_ever() || !n31_has_real_keybag()) return 1;
    return gOrigSBFUserAuthIsAuthCached ? ((BOOL (*)(id, SEL))gOrigSBFUserAuthIsAuthCached)(self, _cmd) : 1;
}
static id hook_ios7_telephony_init(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return NULL; /* No cellular baseband / CommCenter on Nano 7G */
}
static void hook_ios7_noop_void(id self, SEL _cmd) {
    (void)self; (void)_cmd;
}
static unsigned int hook_ios7_rows_spacing_3(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 3u;
}
static IMP gOrigClockIconImage = NULL;
static id hook_clock_icon_image(id self, SEL _cmd, id name, int opts) {
    id img = gOrigClockIconImage
        ? ((id (*)(id, SEL, id, int))gOrigClockIconImage)(self, _cmd, name, opts)
        : NULL;
    if (img)
        return img;
    /* iOS 10 SpringBoard.app/Assets.car ships ClockIconBackgroundSquare only at @2x.
     * Fall back to the pre-masked 60x60 1x dial PNG staged by build_ios10_rootfs.py. */
    Class clsImg = objc_getClass("UIImage");
    if (!clsImg) return NULL;
    const char *p = (opts == 0)
        ? "/System/Library/CoreServices/SpringBoard.app/ClockIconBackgroundSquare_masked.png"
        : "/System/Library/CoreServices/SpringBoard.app/ClockIconBackgroundSquare.png";
    id fallback = MSG_ID1((id)clsImg, sel_registerName("imageWithContentsOfFile:"), nsstr(p));
    if (!fallback && opts == 0)
        fallback = MSG_ID1((id)clsImg, sel_registerName("imageWithContentsOfFile:"),
                           nsstr("/System/Library/CoreServices/SpringBoard.app/ClockIconBackgroundSquare.png"));
    return fallback;
}
static IMP gOrigIconLegibImageForLabel = NULL;
static IMP gOrigSBFImageFromCtx        = NULL;
static int gInIconLegibImage           = 0;
static id hook_icon_legib_image_for_label(id self, SEL _cmd, id labelImg, id params) {
    gInIconLegibImage++;
    id res = gOrigIconLegibImageForLabel
        ? ((id (*)(id, SEL, id, id))gOrigIconLegibImageForLabel)(self, _cmd, labelImg, params)
        : NULL;
    gInIconLegibImage--;
    return res;
}
static id hook_sbf_image_from_ctx(id self, SEL _cmd, CGSize size, float scale,
                                  long type, id pool, id drawing, id encapsulation) {
    if (gInIconLegibImage > 0 && type == 2 && scale <= 1.5f) {
        /* iOS 10 @1x LA08 (type=2) legibility shadow blur writes corrupted opaque-black
         * (L=0x03..0x04, A=0xFF) pixels in the bottom-right 4x5 corner of every icon
         * label shadow. Render that shadow in native RGBA (type=0, pool=nil) instead. */
        type = 0;
        pool = NULL;
    }
    return gOrigSBFImageFromCtx
        ? ((id (*)(id, SEL, CGSize, float, long, id, id, id))gOrigSBFImageFromCtx)(
              self, _cmd, size, scale, type, pool, drawing, encapsulation)
        : NULL;
}
static IMP gOrigClockUpdateUnanim = NULL;
static IMP gOrigClockTimerFired   = NULL;
static IMP gOrigClockSetAnim      = NULL;
static id n31_clock_941_components(void) {
    static id sComps = NULL;
    if (!sComps) {
        Class cls = objc_getClass("NSDateComponents");
        if (!cls) return NULL;
        id c = MSG_ID(MSG_ID((id)cls, sel_registerName("alloc")), sel_registerName("init"));
        if (!c) return NULL;
        ((void (*)(id, SEL, int))objc_msgSend)(c, sel_registerName("setHour:"), 9);
        ((void (*)(id, SEL, int))objc_msgSend)(c, sel_registerName("setMinute:"), 41);
        ((void (*)(id, SEL, int))objc_msgSend)(c, sel_registerName("setSecond:"), 0);
        if (class_getInstanceMethod(cls, sel_registerName("setNanosecond:")))
            ((void (*)(id, SEL, int))objc_msgSend)(c, sel_registerName("setNanosecond:"), 0);
        sComps = c;
    }
    return sComps;
}
static void hook_clock_update_unanim(id self, SEL _cmd, id comps) {
    if (n31_screenshot_mode()) {
        id c = n31_clock_941_components();
        if (c) comps = c;
    }
    if (gOrigClockUpdateUnanim)
        ((void (*)(id, SEL, id))gOrigClockUpdateUnanim)(self, _cmd, comps);
}
static void hook_clock_timer_fired(id self, SEL _cmd, id comps, unsigned int flags) {
    if (n31_screenshot_mode()) {
        id c = n31_clock_941_components();
        if (c) comps = c;
    }
    if (gOrigClockTimerFired)
        ((void (*)(id, SEL, id, unsigned int))gOrigClockTimerFired)(self, _cmd, comps, flags);
}
static void hook_clock_set_anim(id self, SEL _cmd, signed char anim) {
    if (n31_screenshot_mode())
        anim = 0;
    if (gOrigClockSetAnim)
        ((void (*)(id, SEL, signed char))gOrigClockSetAnim)(self, _cmd, anim);
}
static float hook_ios7_root_top_inset(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 12.0f;
}
static float hook_ios7_root_bot_inset(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 12.0f;
}
static IMP gOrigIOS7StaticWPInit = NULL;
static IMP gOrigIOS7StaticWPInitTreat = NULL;
static id n31_ios7_load_default_wp_img(void) {
    Class clsImg = objc_getClass("UIImage");
    if (!clsImg) return NULL;
    static const char *const kPaths[] = {
        "/Library/Wallpaper/iPhone/101~iphone.png",
        "/Library/Wallpaper/iPhone/101.png",
        "/Library/Wallpaper/iPod/100.MountainStars~ipod.png",
        "/Library/Wallpaper/iPod/100.MountainStars@2x~ipod.png",
        "/Library/Wallpaper/iPod/100.Mars_HERO~ipod.png",
        "/Library/Wallpaper/iPod/100.Mars_HERO@2x~ipod.png",
        "/Library/Wallpaper/iPhone/050.WWDC2016~iphone.jpg",
        "/Library/Wallpaper/iPhone/050.WWDC2016@2x~iphone.jpg",
    };
    SEL sImg = sel_registerName("imageWithContentsOfFile:");
    for (unsigned i = 0; i < sizeof(kPaths) / sizeof(kPaths[0]); i++) {
        id img = MSG_ID1((id)clsImg, sImg, nsstr(kPaths[i]));
        if (img) return img;
    }
    return NULL;
}
static IMP gOrigIOS8StaticWPInitVar = NULL;
static IMP gOrigIOS8StaticWPInitTreatVar = NULL;
static IMP gOrigIOS9StaticWPInitVarOpts = NULL;
static IMP gOrigIOS10StaticWPInitCacheVarOpts = NULL;
static id n31_ios8_ensure_wp_img(id img) {
    int (*fn_access)(const char *, int) = (int (*)(const char *, int))dlsym((void *)-2, "access");
    int has_custom = (fn_access && fn_access("/var/mobile/Library/SpringBoard/HomeBackground.cpbitmap", 0) == 0);
    if (!img || !has_custom) {
        id def = n31_ios7_load_default_wp_img();
        if (def) return def;
    }
    return img;
}
static id hook_ios8_static_wp_init_var(id self, SEL _cmd, CGRect frame, id img, int variant) {
    img = n31_ios8_ensure_wp_img(img);
    return gOrigIOS8StaticWPInitVar
        ? ((id (*)(id, SEL, CGRect, id, int))gOrigIOS8StaticWPInitVar)(self, _cmd, frame, img, variant)
        : self;
}
static id hook_ios8_static_wp_init_treat_var(id self, SEL _cmd, CGRect frame, id img, BOOL treat, int variant) {
    (void)treat;
    img = n31_ios8_ensure_wp_img(img);
    return gOrigIOS8StaticWPInitTreatVar
        ? ((id (*)(id, SEL, CGRect, id, BOOL, int))gOrigIOS8StaticWPInitTreatVar)(self, _cmd, frame, img, 0, variant)
        : self;
}
static id hook_ios9_static_wp_init_var_opts(id self, SEL _cmd, CGRect frame, id img, int variant, unsigned int options) {
    img = n31_ios8_ensure_wp_img(img);
    /* Bit 0 = treated (0), bit 1 = forceNoTreatment (1): skip CoreImage GPU shader treatment on MBX */
    return gOrigIOS9StaticWPInitVarOpts
        ? ((id (*)(id, SEL, CGRect, id, int, unsigned int))gOrigIOS9StaticWPInitVarOpts)(self, _cmd, frame, img, variant, (options & ~1u) | 2u)
        : self;
}
static id hook_ios9_displayed_surface_img_nil(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    /* Force -[SBFStaticWallpaperView _setupContentView] to use crisp _displayedImage instead of CoreImage-treated IOSurface */
    return NULL;
}
static id hook_ios10_static_wp_init_cache_var_opts(id self, SEL _cmd, CGRect frame, id img, id cacheGroup, int variant, unsigned int options) {
    img = n31_ios8_ensure_wp_img(img);
    return gOrigIOS10StaticWPInitCacheVarOpts
        ? ((id (*)(id, SEL, CGRect, id, id, int, unsigned int))gOrigIOS10StaticWPInitCacheVarOpts)(self, _cmd, frame, img, cacheGroup, variant, (options & ~1u) | 2u)
        : self;
}
static id hook_ios7_static_wp_init(id self, SEL _cmd, CGRect frame, id img) {
    if (!img) img = n31_ios7_load_default_wp_img();
    return gOrigIOS7StaticWPInit
        ? ((id (*)(id, SEL, CGRect, id))gOrigIOS7StaticWPInit)(self, _cmd, frame, img)
        : self;
}
static id hook_ios7_static_wp_init_treat(id self, SEL _cmd, CGRect frame, id img, BOOL treat) {
    (void)treat;
    if (!img) img = n31_ios7_load_default_wp_img();
    /* Skip CoreImage GPU wallpaper treatment (treat=NO) so raw 101~iphone.png renders directly */
    return gOrigIOS7StaticWPInitTreat
        ? ((id (*)(id, SEL, CGRect, id, BOOL))gOrigIOS7StaticWPInitTreat)(self, _cmd, frame, img, 0)
        : self;
}

static int gN31BlurIsSB = -1;
static int n31_ios7_blur_quality(void) {
    if (gN31BlurIsSB < 0) {
        gN31BlurIsSB = 0;
        Class clsB = objc_getClass("NSBundle");
        if (clsB) {
            id mb = MSG_ID((id)clsB, sel_registerName("mainBundle"));
            id bidObj = mb ? MSG_ID(mb, sel_registerName("bundleIdentifier")) : NULL;
            const char *cs = bidObj ? MSG_CSTR(bidObj, sel_registerName("UTF8String")) : NULL;
            if (cs && strcmp(cs, "com.apple.springboard") == 0) gN31BlurIsSB = 1;
        }
    }
    /* Keep full frosted-glass blur (100) on SpringBoard dock/folders/Control Center,
     * and use crisp standard translucent bars (10) in UIKit apps to prevent iOS 7
     * CABackdropLayer oversized blur overlays & save 2-4 MiB FBO RAM per app! */
    return gN31BlurIsSB ? 100 : 10;
}
static int hook_ios7_graphics_quality(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return n31_ios7_blur_quality();
}
static int hook_ios7_adjust_graphics_quality(id self, SEL _cmd, int q) {
    (void)self; (void)_cmd; (void)q;
    return n31_ios7_blur_quality();
}
static BOOL hook_ios7_motion_effects_yes(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 1;
}
static void install_ios7_blur_hooks(void) {
    static int done = 0;
    if (done) return;
    if (!objc_getClass("_UIBackdropView")) return;
    done = 1;
    (void)swizzle_inst("UIDevice", "_graphicsQuality", (IMP)hook_ios7_graphics_quality);
    (void)swizzle_inst("UIDevice", "_graphicsQualityIncludingMediumN41:", (IMP)hook_ios7_graphics_quality);
    (void)swizzle_inst("UIDevice", "_keyboardGraphicsQuality", (IMP)hook_ios7_graphics_quality);
    (void)swizzle_cls("_UIBackdropView", "adjustGraphicsQualityForAccessibilityIfNeeded:", (IMP)hook_ios7_adjust_graphics_quality);
}

static IMP gOrigSafariToolbarLayout = NULL;
static IMP gOrigButtonBarLayout = NULL;
static IMP gOrigSafariAddrLayout = NULL;
static IMP gOrigCKEntryLayout = NULL;
static IMP gOrigAwayMediaLayout = NULL;
static int gIsMapsApp = 0;
static int gInToolbarFit = 0;

static void n31_fit_toolbar_subviews(id self) {
    if (!self || gInToolbarFit) return;
    gInToolbarFit = 1;
    CGRect tf = msg_rect(self, sFrame);
    if (tf.size.w > gRealW + 1.0f && tf.size.w <= 340.0f) {
        tf.size.w = gRealW;
        MSG_SET_RECT(self, sSetFrame, tf);
    }
    CGRect tb = msg_rect(self, sBounds);
    if (tb.size.w <= 10.0f || tb.size.w > gRealW + 2.0f) {
        gInToolbarFit = 0;
        return;
    }
    id subs = MSG_ID(self, sSubviews);
    if (!subs) { gInToolbarFit = 0; return; }
    unsigned n = MSG_UINT(subs, sCount);
    static id btns[16];
    unsigned nb = 0;
    float maxRight = 0.0f;
    float totalW = 0.0f;
    int hasSegCtrl = 0;
    for (unsigned i = 0; i < n && nb < 16; i++) {
        id v = MSG_ID_UINT(subs, sObjAtIdx, i);
        if (!v) continue;
        if (n31_view_is_hidden(v)) continue;
        /* Skip full-width background / hairline / backdrop views */
        CGRect f = msg_rect(v, sFrame);
        if (f.size.w < 10.0f || f.size.h < 10.0f) continue;
        if (f.size.w >= tb.size.w - 4.0f) continue;
        if (is_kind_of(v, "_UIToolbarBackground") || is_kind_of(v, "_UIBarBackground") ||
            is_kind_of(v, "_UIBackdropView") || is_kind_of(v, "UIImageView")) {
            /* Keep UIImageView only if small interactive icon inside toolbar */
            if (is_kind_of(v, "UIImageView") && f.size.w > 44.0f) continue;
            if (!is_kind_of(v, "UIImageView")) continue;
        }
        if (is_kind_of(v, "UISegmentedControl")) hasSegCtrl = 1;
        btns[nb++] = v;
        totalW += f.size.w;
        if (f.origin.x + f.size.w > maxRight) maxRight = f.origin.x + f.size.w;
    }
    if (nb >= 2 || (gIsMapsApp && hasSegCtrl && nb >= 1)) {
        /* Sort left-to-right by x */
        for (unsigned i = 0; i < nb; i++) {
            for (unsigned j = i + 1; j < nb; j++) {
                if (msg_rect(btns[j], sFrame).origin.x < msg_rect(btns[i], sFrame).origin.x) {
                    id tmp = btns[i]; btns[i] = btns[j]; btns[j] = tmp;
                }
            }
        }
        /* In iOS 2-5 Maps, the bottom-right page-curl button is an overlay sibling (~40-44px wide)
         * or a right-edge button whose tilted corner protrudes ~4px left of its frame. Reserve
         * clean breathing room so "Directions" NEVER touches the page-curl corner on any iOS! */
        float rightEdge = tb.size.w - 2.0f;
        int mapsReserveCurl = 0;
        if (gIsMapsApp && hasSegCtrl) {
            CGRect lastF = msg_rect(btns[nb - 1], sFrame);
            if (is_kind_of(btns[nb - 1], "UISegmentedControl") || lastF.size.w > 46.0f) {
                mapsReserveCurl = 1;
                rightEdge = tb.size.w - 44.0f;
            }
        }
        int overlap = (maxRight > rightEdge) ? 1 : 0;
        for (unsigned i = 1; i < nb && !overlap; i++) {
            CGRect prev = msg_rect(btns[i - 1], sFrame);
            CGRect cur  = msg_rect(btns[i], sFrame);
            float pad = (gIsMapsApp && hasSegCtrl && i == nb - 1) ? 5.0f : 1.0f;
            if (prev.origin.x + prev.size.w + pad > cur.origin.x) overlap = 1;
        }
        /* Photos PLToolbar 2-button bar (Share at x=12, Play at x=154 = 320px center): recenter Play! */
        if (!overlap && nb == 2 && !hasSegCtrl) {
            CGRect f0 = msg_rect(btns[0], sFrame);
            CGRect f1 = msg_rect(btns[1], sFrame);
            if (f0.origin.x < 30.0f && f1.origin.x >= 135.0f && f1.origin.x <= 185.0f && f1.size.w < 44.0f) {
                f1.origin.x = (float)(int)((tb.size.w - f1.size.w) * 0.5f);
                MSG_SET_RECT(btns[1], sSetFrame, f1);
            }
        }
        if (overlap) {
            float avail = rightEdge - 4.0f;
            float minGap = ((gIsMapsApp && hasSegCtrl) ? 6.0f : 4.0f) * (float)(nb - 1);
            if (totalW + minGap > avail && totalW > 1.0f) {
                float fixedW = 0.0f, flexW = 0.0f;
                for (unsigned i = 0; i < nb; i++) {
                    CGRect f = msg_rect(btns[i], sFrame);
                    if (is_kind_of(btns[i], "UISegmentedControl") || f.size.w > 46.0f) flexW += f.size.w;
                    else fixedW += f.size.w;
                }
                float flexAvail = avail - minGap - fixedW;
                if (flexW > 1.0f && flexAvail > 40.0f) {
                    float ratio = flexAvail / flexW;
                    if (ratio < 0.50f) ratio = 0.50f;
                    if (ratio > 1.0f) ratio = 1.0f;
                    SEL sNumSeg = sel_registerName("numberOfSegments");
                    SEL sSetSegW = sel_registerName("setWidth:forSegmentAtIndex:");
                    for (unsigned i = 0; i < nb; i++) {
                        CGRect f = msg_rect(btns[i], sFrame);
                        if (is_kind_of(btns[i], "UISegmentedControl") || f.size.w > 46.0f) {
                            float nw = (float)(int)(f.size.w * ratio);
                            if (is_kind_of(btns[i], "UISegmentedControl") &&
                                MSG_BOOL1(btns[i], sel_registerName("respondsToSelector:"), (id)sNumSeg)) {
                                unsigned nseg = MSG_UINT(btns[i], sNumSeg);
                                if (nseg >= 2 && nseg <= 8) {
                                    float sw = (float)(int)(nw / (float)nseg);
                                    for (unsigned si = 0; si < nseg; si++) {
                                        ((void (*)(id, SEL, float, unsigned))objc_msgSend)(btns[i], sSetSegW, sw, si);
                                    }
                                    nw = sw * (float)nseg;
                                }
                            }
                            f.size.w = nw;
                            MSG_SET_RECT(btns[i], sSetFrame, f);
                        }
                    }
                } else {
                    /* All toolbar items are equal-width icon buttons (e.g. Safari 5-button bottom bar):
                     * shrink proportionally so all 5 buttons fit cleanly inside 240px with zero cutoff! */
                    float ratio = (avail - minGap) / totalW;
                    if (ratio < 0.55f) ratio = 0.55f;
                    if (ratio > 1.0f) ratio = 1.0f;
                    for (unsigned i = 0; i < nb; i++) {
                        CGRect f = msg_rect(btns[i], sFrame);
                        float nw = (float)(int)(f.size.w * ratio);
                        if (nw < 28.0f) nw = 28.0f;
                        f.size.w = nw;
                        MSG_SET_RECT(btns[i], sSetFrame, f);
                    }
                }
            }
            /* Recompute totalW after shrinking wide controls */
            totalW = 0.0f;
            for (unsigned i = 0; i < nb; i++) totalW += msg_rect(btns[i], sFrame).size.w;
            float gap = (nb > 1) ? ((avail - totalW) / (float)(nb - 1)) : 0.0f;
            if (gap < 2.0f) gap = 2.0f;
            if (gap > 8.0f && mapsReserveCurl) gap = 6.0f;
            float curX = 4.0f;
            if (!mapsReserveCurl && totalW + gap * (float)(nb - 1) < avail)
                curX = (rightEdge + 2.0f - (totalW + gap * (float)(nb - 1))) * 0.5f;
            for (unsigned i = 0; i < nb; i++) {
                CGRect f = msg_rect(btns[i], sFrame);
                f.origin.x = (float)(int)curX;
                if (f.origin.x + f.size.w > rightEdge)
                    f.origin.x = rightEdge - f.size.w;
                if (f.origin.x < 2.0f) f.origin.x = 2.0f;
                MSG_SET_RECT(btns[i], sSetFrame, f);
                curX += f.size.w + gap;
            }
        }
    }
    gInToolbarFit = 0;
}

static IMP gOrigToolbarSetItems = NULL;
static IMP gOrigPLToolbarLayout = NULL;

static void hook_safari_toolbar_layout(id self, SEL _cmd) {
    if (gOrigSafariToolbarLayout) ((void (*)(id, SEL))gOrigSafariToolbarLayout)(self, _cmd);
    n31_fit_toolbar_subviews(self);
}

static void hook_toolbar_set_items(id self, SEL _cmd, id items, BOOL anim) {
    if (gOrigToolbarSetItems) ((void (*)(id, SEL, id, BOOL))gOrigToolbarSetItems)(self, _cmd, items, anim);
    n31_fit_toolbar_subviews(self);
}

static void hook_pl_toolbar_layout(id self, SEL _cmd) {
    if (gOrigPLToolbarLayout) ((void (*)(id, SEL))gOrigPLToolbarLayout)(self, _cmd);
    n31_fit_toolbar_subviews(self);
}

static void hook_button_bar_layout(id self, SEL _cmd) {
    if (gOrigButtonBarLayout) ((void (*)(id, SEL))gOrigButtonBarLayout)(self, _cmd);
    n31_fit_toolbar_subviews(self);
}

static void hook_safari_addr_layout(id self, SEL _cmd) {
    static int in_addr = 0;
    if (gOrigSafariAddrLayout) ((void (*)(id, SEL))gOrigSafariAddrLayout)(self, _cmd);
    if (!self || in_addr) return;
    in_addr = 1;
    CGRect f = msg_rect(self, sFrame);
    if (f.size.w > gRealW + 1.0f && f.size.w <= 340.0f) {
        f.size.w = gRealW;
        MSG_SET_RECT(self, sSetFrame, f);
    }
    /* Refit Safari AddressView / BrowserHeaderView subviews (URL field + Google Search field)
     * horizontally into 240px when Apple laid them out for 320px so neither bar is cut off! */
    id subs = MSG_ID(self, sSubviews);
    if (subs) {
        unsigned n = MSG_UINT(subs, sCount);
        float maxR = 0.0f;
        for (unsigned i = 0; i < n; i++) {
            id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (!sv || n31_view_is_hidden(sv)) continue;
            CGRect sf = msg_rect(sv, sFrame);
            if (sf.size.w > 12.0f && sf.origin.x + sf.size.w > maxR)
                maxR = sf.origin.x + sf.size.w;
        }
        if (maxR > gRealW + 2.0f && maxR <= 340.0f) {
            float sc = (gRealW - 4.0f) / maxR;
            for (unsigned i = 0; i < n; i++) {
                id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
                if (!sv || n31_view_is_hidden(sv)) continue;
                CGRect sf = msg_rect(sv, sFrame);
                if (sf.size.w > 12.0f && sf.size.w <= 340.0f) {
                    sf.origin.x = (float)(int)(sf.origin.x * sc + 1.0f);
                    sf.size.w   = (float)(int)(sf.size.w * sc);
                    if (sf.origin.x + sf.size.w > gRealW - 2.0f)
                        sf.size.w = (gRealW - 2.0f) - sf.origin.x;
                    if (sf.size.w >= 12.0f)
                        MSG_SET_RECT(sv, sSetFrame, sf);
                }
            }
        }
    }
    in_addr = 0;
}

/* iOS 5/6 Messages compose bar (CKMessageEntryView): expand content entry field and pin Send
 * button flush to the right edge of 240px width so there is zero wasted right space. */
static void hook_ck_entry_layout(id self, SEL _cmd) {
    static int in_ck = 0;
    if (gOrigCKEntryLayout) ((void (*)(id, SEL))gOrigCKEntryLayout)(self, _cmd);
    if (!self || in_ck || !n31_is_240w_mode()) return;
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w < 200.0f || b.size.w > 260.0f) return;
    in_ck = 1;
    id subs = MSG_ID(self, sSubviews);
    if (subs) {
        unsigned n = MSG_UINT(subs, sCount);
        id sendBtn = NULL;
        id contentV = NULL;
        id photoBtn = NULL;
        for (unsigned i = 0; i < n; i++) {
            id v = MSG_ID_UINT(subs, sObjAtIdx, i);
            if (!v || n31_view_is_hidden(v)) continue;
            CGRect f = msg_rect(v, sFrame);
            if (is_kind_of(v, "CKContentEntryView") || is_kind_of(v, "UIScrollView") ||
                is_kind_of(v, "UIImageView")) {
                if (f.size.w >= 60.0f && f.size.w < b.size.w - 30.0f && f.origin.x < b.size.w * 0.5f) {
                    if (is_kind_of(v, "CKContentEntryView") || !contentV) contentV = v;
                }
            } else if (is_kind_of(v, "UIButton")) {
                if (f.origin.x >= b.size.w * 0.45f && f.size.w >= 36.0f && f.size.w <= 80.0f)
                    sendBtn = v;
                else if (f.origin.x < 40.0f && f.size.w <= 44.0f)
                    photoBtn = v;
            }
        }
        if (sendBtn) {
            CGRect sf = msg_rect(sendBtn, sFrame);
            if (sf.origin.x + sf.size.w < b.size.w - 8.0f) {
                sf.origin.x = b.size.w - 5.0f - sf.size.w;
                MSG_SET_RECT(sendBtn, sSetFrame, sf);
            }
            if (contentV) {
                CGRect cf = msg_rect(contentV, sFrame);
                float leftX = photoBtn ? (msg_rect(photoBtn, sFrame).origin.x + msg_rect(photoBtn, sFrame).size.w + 4.0f) : 6.0f;
                float wantW = sf.origin.x - 5.0f - leftX;
                if (wantW > cf.size.w + 4.0f && wantW > 60.0f) {
                    cf.origin.x = leftX;
                    cf.size.w = wantW;
                    MSG_SET_RECT(contentV, sSetFrame, cf);
                }
            }
        }
    }
    in_ck = 0;
}

/* iOS 5/6 Double-click Home Lock Screen Media Controls (SBAwayMediaControlsView):
 * scale 320px media bar cleanly to 240px centered horizontally! */
static void hook_away_media_ctrl_layout(id self, SEL _cmd) {
    static int in_am = 0;
    if (gOrigAwayMediaLayout) ((void (*)(id, SEL))gOrigAwayMediaLayout)(self, _cmd);
    if (!self || in_am || !n31_is_240w_mode()) return;
    CGRect b = msg_rect(self, sBounds);
    if (b.size.w >= 260.0f && b.size.w <= 340.0f) {
        in_am = 1;
        float sc = gRealW / b.size.w;
        MSG_SET_XFORM(self, sSetTransform, make_scale(sc, sc));
        CGPoint ctr = msg_point(self, sCenter);
        ctr.x = gRealW * 0.5f;
        MSG_SET_PT(self, sSetCenter, ctr);
        in_am = 0;
    }
}

static void n31_install_pl_hooks_if_loaded(void) {
    if (!gOrigPLTileDefZoom && objc_getClass("PLPhotoTileViewController")) {
        gOrigPLTileDefZoom = swizzle_inst("PLPhotoTileViewController", "defaultZoomScale", (IMP)hook_pl_tile_def_zoom);
        gOrigPLTileMinZoom = swizzle_inst("PLPhotoTileViewController", "minZoomScale", (IMP)hook_pl_tile_min_zoom);
        gOrigPLTileAdjVOff = swizzle_inst("PLPhotoTileViewController", "_adjustScrollViewVerticalContentOffset", (IMP)hook_pl_tile_adj_voff);
    }
    if (!n31_orig_pl_thumb_cell_layout && objc_getClass("PLThumbnailTableCell")) {
        n31_orig_pl_thumb_cell_layout   = swizzle_inst("PLThumbnailTableCell", "layoutSubviews", (IMP)n31_hook_pl_thumb_cell_layout);
        n31_orig_pl_thumb_cell_setframe = swizzle_inst("PLThumbnailTableCell", "setFrame:", (IMP)n31_hook_pl_thumb_cell_setframe);
    }
    if (!n31_orig_pl_album_cell_layout && objc_getClass("PLAlbumViewCell")) {
        n31_orig_pl_album_cell_layout = swizzle_inst("PLAlbumViewCell", "layoutSubviews", (IMP)n31_hook_pl_album_cell_layout);
    }
    if (!n31_orig_pl_table_row_height && objc_getClass("PLHighlightingTableView")) {
        n31_orig_pl_table_row_height     = swizzle_inst("PLHighlightingTableView", "rowHeight", (IMP)n31_hook_pl_table_row_height);
        n31_orig_pl_table_set_row_height = swizzle_inst("PLHighlightingTableView", "setRowHeight:", (IMP)n31_hook_pl_table_set_row_height);
    }
    if (!n31_orig_pl_album_height_for_row && objc_getClass("PLAlbumView")) {
        n31_orig_pl_album_height_for_row = swizzle_inst("PLAlbumView", "tableView:heightForRowAtIndexPath:", (IMP)n31_hook_pl_album_height_for_row);
    }
    if (!gOrigPLToolbarLayout && objc_getClass("PLToolbar")) {
        gOrigPLToolbarLayout = swizzle_inst("PLToolbar", "layoutSubviews", (IMP)hook_pl_toolbar_layout);
    }
}

static IMP gOrigBundleLoad = NULL;
static BOOL hook_bundle_load(id self, SEL _cmd) {
    BOOL ok = gOrigBundleLoad ? ((BOOL (*)(id, SEL))gOrigBundleLoad)(self, _cmd) : 0;
    if (ok && ((!gOrigPLTileDefZoom && objc_getClass("PLPhotoTileViewController")) ||
               (!n31_orig_pl_thumb_cell_layout && objc_getClass("PLThumbnailTableCell")) ||
               (!n31_orig_pl_album_cell_layout && objc_getClass("PLAlbumViewCell")))) {
        n31_install_pl_hooks_if_loaded();
    }
    if (ok && !gOrigDevicePINLayout && objc_getClass("DevicePINPane")) {
        gOrigDevicePINLayout = swizzle_inst("DevicePINPane", "layoutSubviews", (IMP)hook_devicepin_layout);
    }
    if (ok && !gOrigTPPhonePadLayout && objc_getClass("TPPhonePad")) {
        gOrigTPPhonePadLayout = swizzle_inst("TPPhonePad", "layoutSubviews", (IMP)hook_tp_phonepad_layout);
    }
    return ok;
}

static int n31_klog(const char *msg) {
    if (!msg || !msg[0]) return -1;
    static int (*fn_sysctlbyname)(const char *, void *, size_t *, void *, size_t) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_sysctlbyname = (int (*)(const char *, void *, size_t *, void *, size_t))dlsym((void *)-2, "sysctlbyname");
    }
    if (!fn_sysctlbyname) return -1;
    size_t len = 0;
    while (msg[len]) len++;
    return fn_sysctlbyname("kern.n31_ctl", NULL, NULL, (void *)msg, len);
}

static int n31_ctl_read(char *buf, size_t cap) {
    if (!buf || cap < 2) return -1;
    static int (*fn_sysctlbyname)(const char *, void *, size_t *, void *, size_t) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        fn_sysctlbyname = (int (*)(const char *, void *, size_t *, void *, size_t))dlsym((void *)-2, "sysctlbyname");
    }
    if (!fn_sysctlbyname) return -1;
    size_t len = cap - 1;
    if (fn_sysctlbyname("kern.n31_ctl", buf, &len, NULL, 0) != 0) return -1;
    if (len >= cap) len = cap - 1;
    buf[len] = '\0';
    return (int)len;
}

static char gN31TestBid[128] = "";
static unsigned int gN31CtlLastSeq = 0;
static int gN31AppReadyLogged = 0;
static int gN31AppReadyTries = 0;
static id gN31TestCtlSingleton = NULL;

static int n31_getpid_dyn(void) {
    static int (*fn_getpid)(void) = NULL;
    if (!fn_getpid) fn_getpid = (int (*)(void))dlsym((void *)-2, "getpid");
    return fn_getpid ? fn_getpid() : 0;
}

static void n31_ctl_exec_launch(unsigned int seq, const char *bid) {
    char logbuf[256];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    if (!bid || !bid[0]) {
        snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u LAUNCH err=empty", seq);
        n31_klog(logbuf);
        return;
    }
    id nsBid = nsstr(bid);
    int ok = 0;
    const char *method = "none";

    /* Method 1 (iOS 1-5 safe, zero Mach IPC self-deadlock!):
     * SBApplicationController -> SBUIController activateApplication* / launchIcon: */
    Class clsAC = objc_getClass("SBApplicationController");
    id ac = clsAC ? MSG_ID((id)clsAC, sel_registerName("sharedInstance")) : NULL;
    id sbApp = NULL;
    if (ac) {
        SEL sByBid = sel_registerName("applicationWithBundleIdentifier:");
        SEL sByDid = sel_registerName("applicationWithDisplayIdentifier:");
        if (MSG_BOOL1(ac, sel_registerName("respondsToSelector:"), (id)sByBid))
            sbApp = MSG_ID1(ac, sByBid, nsBid);
        if (!sbApp && MSG_BOOL1(ac, sel_registerName("respondsToSelector:"), (id)sByDid))
            sbApp = MSG_ID1(ac, sByDid, nsBid);
    }
    if (sbApp && !objc_getClass("SBWorkspace")) {
        Class clsUI = objc_getClass("SBUIController");
        id uic = clsUI ? MSG_ID((id)clsUI, sel_registerName("sharedInstance")) : NULL;
        if (uic) {
            SEL sAct1 = sel_registerName("activateApplicationFromSwitcher:");
            SEL sAct2 = sel_registerName("activateApplicationAnimated:");
            SEL sAct3 = sel_registerName("activateApplication:");
            if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sAct2)) {
                MSG_VOID1(uic, sAct2, sbApp);
                ok = 1; method = "uic_activateAnim";
            } else if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sAct1)) {
                MSG_VOID1(uic, sAct1, sbApp);
                ok = 1; method = "uic_activateSwitcher";
            } else if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sAct3)) {
                MSG_VOID1(uic, sAct3, sbApp);
                ok = 1; method = "uic_activate";
            } else {
                /* iOS 1/2: launch via SBIconModel -> SBUIController launchIcon: (or icon launch) */
                Class clsIM = objc_getClass("SBIconModel");
                id im = clsIM ? MSG_ID((id)clsIM, sel_registerName("sharedInstance")) : NULL;
                id icon = NULL;
                if (im) {
                    SEL sAI = sel_registerName("applicationIconForDisplayIdentifier:");
                    SEL sI  = sel_registerName("iconForDisplayIdentifier:");
                    if (MSG_BOOL1(im, sel_registerName("respondsToSelector:"), (id)sAI))
                        icon = MSG_ID1(im, sAI, nsBid);
                    if (!icon && MSG_BOOL1(im, sel_registerName("respondsToSelector:"), (id)sI))
                        icon = MSG_ID1(im, sI, nsBid);
                }
                if (icon) {
                    SEL sLI = sel_registerName("launchIcon:");
                    SEL sL  = sel_registerName("launch");
                    if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sLI)) {
                        MSG_VOID1(uic, sLI, icon);
                        ok = 1; method = "uic_launchIcon";
                    } else if (MSG_BOOL1(icon, sel_registerName("respondsToSelector:"), (id)sL)) {
                        MSG_VOID(icon, sL);
                        ok = 1; method = "icon_launch";
                    }
                }
            }
        }
        if (!ok) {
            SEL sActSelf = sel_registerName("activate");
            if (MSG_BOOL1(sbApp, sel_registerName("respondsToSelector:"), (id)sActSelf)) {
                MSG_VOID(sbApp, sActSelf);
                ok = 1; method = "sbApp_activate";
            }
        }
    }

    /* Method 1b (iOS 1 has no SBApplicationController): SBIconModel -> SBUIController launchIcon: */
    if (!ok && !objc_getClass("SBWorkspace")) {
        Class clsIM = objc_getClass("SBIconModel");
        id im = clsIM ? MSG_ID((id)clsIM, sel_registerName("sharedInstance")) : NULL;
        id icon = NULL;
        if (im) {
            SEL sAI = sel_registerName("applicationIconForDisplayIdentifier:");
            SEL sI  = sel_registerName("iconForDisplayIdentifier:");
            if (MSG_BOOL1(im, sel_registerName("respondsToSelector:"), (id)sAI))
                icon = MSG_ID1(im, sAI, nsBid);
            if (!icon && MSG_BOOL1(im, sel_registerName("respondsToSelector:"), (id)sI))
                icon = MSG_ID1(im, sI, nsBid);
        }
        if (icon) {
            Class clsUI = objc_getClass("SBUIController");
            id uic = clsUI ? MSG_ID((id)clsUI, sel_registerName("sharedInstance")) : NULL;
            SEL sLI = sel_registerName("launchIcon:");
            SEL sL  = sel_registerName("launch");
            if (uic && MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sLI)) {
                MSG_VOID1(uic, sLI, icon);
                ok = 1; method = "ios1_launchIcon";
            } else if (MSG_BOOL1(icon, sel_registerName("respondsToSelector:"), (id)sL)) {
                MSG_VOID(icon, sL);
                ok = 1; method = "ios1_iconLaunch";
            }
        }
    }

    /* Method 2 (iOS 6+ with SBWorkspace / backboardd): launchApplicationWithIdentifier:suspended: */
    if (!ok && objc_getClass("SBWorkspace")) {
        id app = n31_shared_application();
        if (app) {
            SEL sLaunch = sel_registerName("launchApplicationWithIdentifier:suspended:");
            if (MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sLaunch)) {
                BOOL r = ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(app, sLaunch, nsBid, 0);
                ok = r ? 1 : 0;
                method = "sb_launchApp";
            }
        }
    }

    /* Method 3: LSApplicationWorkspace openApplicationWithBundleID: (iOS 7-10 fallback) */
    if (!ok) {
        Class clsLS = objc_getClass("LSApplicationWorkspace");
        id ws = clsLS ? MSG_ID((id)clsLS, sel_registerName("defaultWorkspace")) : NULL;
        if (ws) {
            SEL sOpen = sel_registerName("openApplicationWithBundleID:");
            if (MSG_BOOL1(ws, sel_registerName("respondsToSelector:"), (id)sOpen)) {
                BOOL r = ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, sOpen, nsBid);
                ok = r ? 1 : 0;
                method = "ls_open";
            }
        }
    }

    snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u LAUNCH %s ok=%d method=%s",
             seq, bid, ok, method);
    n31_klog(logbuf);
}

static void n31_ctl_exec_home(unsigned int seq) {
    char logbuf[192];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    int ok = 0;
    const char *method = "none";
    Class clsUI = objc_getClass("SBUIController");
    id uic = clsUI ? MSG_ID((id)clsUI, sel_registerName("sharedInstance")) : NULL;
    if (uic) {
        SEL sMenu = sel_registerName("clickedMenuButton");
        if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sMenu)) {
            MSG_VOID(uic, sMenu);
            ok = 1; method = "uic_clickedMenuButton";
        }
    }
    if (!ok) {
        id app = n31_shared_application();
        if (app) {
            SEL sMenu = sel_registerName("menuButtonUp:");
            if (MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sMenu)) {
                MSG_VOID1(app, sMenu, NULL);
                ok = 1; method = "sb_menuButtonUp";
            }
        }
    }
    snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u HOME ok=%d method=%s", seq, ok, method);
    n31_klog(logbuf);
}

static void n31_ctl_exec_unlock(unsigned int seq) {
    char logbuf[192];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    int ok = 0;
    Class clsLSM = objc_getClass("SBLockScreenManager");
    if (clsLSM) {
        id lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstanceIfExists"));
        if (!lsm) lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstance"));
        if (lsm) {
            SEL selUnlock = sel_registerName("unlockUIFromSource:withOptions:");
            if (MSG_BOOL1(lsm, sel_registerName("respondsToSelector:"), (id)selUnlock)) {
                ((void (*)(id, SEL, int, id))objc_msgSend)(lsm, selUnlock, 0, NULL);
                ok = 1;
            }
        }
    } else {
        Class clsAway = objc_getClass("SBAwayController");
        id away = clsAway ? MSG_ID((id)clsAway, sel_registerName("sharedAwayController")) : NULL;
        if (away) {
            SEL s1 = sel_registerName("unlockWithSound:alertDisplay:isAutoUnlock:unlockType:");
            SEL s2 = sel_registerName("unlockWithSound:alertDisplay:");
            SEL s3 = sel_registerName("unlockWithSound:");
            if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s1)) {
                ((void (*)(id, SEL, BOOL, id, BOOL, int))objc_msgSend)(away, s1, 0, NULL, 1, 0);
                ok = 1;
            } else if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s2)) {
                ((void (*)(id, SEL, BOOL, id))objc_msgSend)(away, s2, 0, NULL);
                ok = 1;
            } else if (MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)s3)) {
                ((void (*)(id, SEL, BOOL))objc_msgSend)(away, s3, 0);
                ok = 1;
            }
        }
    }
    snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u UNLOCK ok=%d", seq, ok);
    n31_klog(logbuf);
}

static void n31_ctl_exec_kill(unsigned int seq, const char *target_bid) {
    char logbuf[224];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    int (*fn_kill)(int, int) = (int (*)(int, int))dlsym((void *)-2, "kill");
    int killed = 0;
    Class clsAC = objc_getClass("SBApplicationController");
    id ac = clsAC ? MSG_ID((id)clsAC, sel_registerName("sharedInstance")) : NULL;
    if (ac) {
        SEL sRun = sel_registerName("runningApplications");
        SEL sAll = sel_registerName("allApplications");
        id list = NULL;
        if (MSG_BOOL1(ac, sel_registerName("respondsToSelector:"), (id)sRun))
            list = MSG_ID(ac, sRun);
        else if (MSG_BOOL1(ac, sel_registerName("respondsToSelector:"), (id)sAll))
            list = MSG_ID(ac, sAll);
        if (list) {
            unsigned n = MSG_UINT(list, sCount);
            SEL sBid = sel_registerName("bundleIdentifier");
            SEL sDid = sel_registerName("displayIdentifier");
            SEL sPid = sel_registerName("pid");
            SEL sProc = sel_registerName("process");
            SEL sPState = sel_registerName("processState");
            SEL sKillM = sel_registerName("kill");
            for (unsigned i = 0; i < n; i++) {
                id a = MSG_ID_UINT(list, sObjAtIdx, i);
                if (!a) continue;
                id bidObj = MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sBid)
                    ? MSG_ID(a, sBid) : NULL;
                if (!bidObj && MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sDid))
                    bidObj = MSG_ID(a, sDid);
                const char *abid = bidObj ? MSG_CSTR(bidObj, sel_registerName("UTF8String")) : NULL;
                if (!abid || strcmp(abid, "com.apple.springboard") == 0) continue;
                if (target_bid && target_bid[0] && strcmp(abid, target_bid) != 0) continue;
                int pid = -1;
                if (MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sPid))
                    pid = MSG_INT(a, sPid);
                if (pid <= 1 && MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sProc)) {
                    id pr = MSG_ID(a, sProc);
                    if (pr && MSG_BOOL1(pr, sel_registerName("respondsToSelector:"), (id)sPid))
                        pid = MSG_INT(pr, sPid);
                }
                if (pid <= 1 && MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sPState)) {
                    id ps = MSG_ID(a, sPState);
                    if (ps && MSG_BOOL1(ps, sel_registerName("respondsToSelector:"), (id)sPid))
                        pid = MSG_INT(ps, sPid);
                }
                if (pid > 1 && fn_kill) {
                    if (fn_kill(pid, 9 /* SIGKILL */) == 0) killed++;
                } else if (MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sKillM)) {
                    MSG_VOID(a, sKillM);
                    killed++;
                }
            }
        }
    }
    snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u KILL %s count=%d",
             seq, (target_bid && target_bid[0]) ? target_bid : "ALL", killed);
    n31_klog(logbuf);
}

static void n31_ctl_exec_status(unsigned int seq) {
    char logbuf[256];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    const char *front = "none";
    int front_pid = 0;
    int locked = 0;
    id app = n31_shared_application();
    if (app) {
        SEL sFront = sel_registerName("_accessibilityFrontMostApplication");
        if (MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sFront)) {
            id fa = MSG_ID(app, sFront);
            if (fa) {
                SEL sBid = sel_registerName("bundleIdentifier");
                SEL sDid = sel_registerName("displayIdentifier");
                SEL sPid = sel_registerName("pid");
                id b = MSG_BOOL1(fa, sel_registerName("respondsToSelector:"), (id)sBid)
                    ? MSG_ID(fa, sBid) : NULL;
                if (!b && MSG_BOOL1(fa, sel_registerName("respondsToSelector:"), (id)sDid))
                    b = MSG_ID(fa, sDid);
                if (b) {
                    const char *cs = MSG_CSTR(b, sel_registerName("UTF8String"));
                    if (cs && cs[0]) front = cs;
                }
                if (MSG_BOOL1(fa, sel_registerName("respondsToSelector:"), (id)sPid))
                    front_pid = MSG_INT(fa, sPid);
            }
        }
    }
    Class clsLSM = objc_getClass("SBLockScreenManager");
    if (clsLSM) {
        id lsm = MSG_ID((id)clsLSM, sel_registerName("sharedInstanceIfExists"));
        if (lsm && MSG_BOOL1(lsm, sel_registerName("respondsToSelector:"), (id)sel_registerName("isUILocked")))
            locked = MSG_BOOL(lsm, sel_registerName("isUILocked")) ? 1 : 0;
    } else {
        Class clsAway = objc_getClass("SBAwayController");
        id away = clsAway ? MSG_ID((id)clsAway, sel_registerName("sharedAwayController")) : NULL;
        if (away && MSG_BOOL1(away, sel_registerName("respondsToSelector:"), (id)sel_registerName("isLocked")))
            locked = MSG_BOOL(away, sel_registerName("isLocked")) ? 1 : 0;
    }
    snprintf(logbuf, sizeof(logbuf), "[N31-STATUS] seq=%u front=%s fpid=%d locked=%d sbpid=%d",
             seq, front, front_pid, locked, n31_getpid_dyn());
    n31_klog(logbuf);
}

static void n31_ctl_exec_listapps(unsigned int seq) {
    char logbuf[256];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    Class clsAC = objc_getClass("SBApplicationController");
    id ac = clsAC ? MSG_ID((id)clsAC, sel_registerName("sharedInstance")) : NULL;
    if (!ac) {
        snprintf(logbuf, sizeof(logbuf), "[N31-APPS] seq=%u err=no_ac", seq);
        n31_klog(logbuf);
        return;
    }
    id all = NULL;
    SEL sAll = sel_registerName("allApplications");
    if (MSG_BOOL1(ac, sel_registerName("respondsToSelector:"), (id)sAll))
        all = MSG_ID(ac, sAll);
    if (!all) {
        snprintf(logbuf, sizeof(logbuf), "[N31-APPS] seq=%u count=0", seq);
        n31_klog(logbuf);
        return;
    }
    unsigned n = MSG_UINT(all, sCount);
    SEL sBid = sel_registerName("bundleIdentifier");
    SEL sDid = sel_registerName("displayIdentifier");
    int pos = snprintf(logbuf, sizeof(logbuf), "[N31-APPS] seq=%u ", seq);
    for (unsigned i = 0; i < n; i++) {
        id a = MSG_ID_UINT(all, sObjAtIdx, i);
        if (!a) continue;
        id b = MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sBid) ? MSG_ID(a, sBid) : NULL;
        if (!b && MSG_BOOL1(a, sel_registerName("respondsToSelector:"), (id)sDid)) b = MSG_ID(a, sDid);
        const char *cs = b ? MSG_CSTR(b, sel_registerName("UTF8String")) : NULL;
        if (!cs || !cs[0]) continue;
        int need = 0; while (cs[need]) need++;
        if (pos + need + 2 >= (int)sizeof(logbuf) - 1) {
            n31_klog(logbuf);
            pos = snprintf(logbuf, sizeof(logbuf), "[N31-APPS] seq=%u ", seq);
        }
        pos += snprintf(logbuf + pos, sizeof(logbuf) - (size_t)pos, "%s,", cs);
    }
    n31_klog(logbuf);
    snprintf(logbuf, sizeof(logbuf), "[N31-APPS-END] seq=%u total=%u", seq, n);
    n31_klog(logbuf);
}

static void n31_ctl_exec_powerdown(unsigned int seq) {
    char logbuf[192];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    int ok = 0;
    Class clsUI = objc_getClass("SBUIController");
    id uic = clsUI ? MSG_ID((id)clsUI, sel_registerName("sharedInstance")) : NULL;
    Class clsPD = objc_getClass("SBPowerDownController");
    id pd = clsPD ? MSG_ID((id)clsPD, sel_registerName("sharedInstance")) : NULL;
    if (pd) {
        SEL sOrder = sel_registerName("orderFront");
        if (MSG_BOOL1(pd, sel_registerName("respondsToSelector:"), (id)sOrder)) {
            MSG_VOID(pd, sOrder);
            ok = 1;
        }
    }
    if (!ok && uic) {
        SEL sPD = sel_registerName("powerDownRequested:");
        if (MSG_BOOL1(uic, sel_registerName("respondsToSelector:"), (id)sPD)) {
            MSG_VOID1(uic, sPD, NULL);
            ok = 1;
        }
    }
    if (!ok) {
        id app = n31_shared_application();
        SEL sPD = sel_registerName("powerDown");
        if (app && MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sPD)) {
            MSG_VOID(app, sPD);
            ok = 1;
        }
    }
    snprintf(logbuf, sizeof(logbuf), "[N31-CTL-ACK] seq=%u POWERDOWN ok=%d", seq, ok);
    n31_klog(logbuf);
}

static id n31_bt_pair_obs = NULL;

static id n31_bt_extract_device(id candidate, Class clsDev) {
    if (!candidate) return NULL;
    if (clsDev && MSG_BOOL1(candidate, sel_registerName("isKindOfClass:"), (id)clsDev))
        return candidate;
    Class clsDict = objc_getClass("NSDictionary");
    if (clsDict && MSG_BOOL1(candidate, sel_registerName("isKindOfClass:"), (id)clsDict)) {
        id d = MSG_ID1(candidate, sel_registerName("objectForKey:"), nsstr("device"));
        if (d && (!clsDev || MSG_BOOL1(d, sel_registerName("isKindOfClass:"), (id)clsDev)))
            return d;
        id vals = MSG_ID(candidate, sel_registerName("allValues"));
        if (vals) {
            unsigned n = MSG_UINT(vals, sCount);
            for (unsigned i = 0; i < n; i++) {
                id v = MSG_ID_UINT(vals, sObjAtIdx, i);
                if (v && clsDev && MSG_BOOL1(v, sel_registerName("isKindOfClass:"), (id)clsDev))
                    return v;
            }
        }
    }
    return NULL;
}

static void n31_bt_pair_handle_notif(id self, SEL _cmd, id notif) {
    (void)self; (void)_cmd;
    if (!notif) return;
    id nameObj = MSG_ID(notif, sel_registerName("name"));
    const char *nname = nameObj ? MSG_CSTR(nameObj, sel_registerName("UTF8String")) : "?";
    id obj = MSG_ID(notif, sel_registerName("object"));
    id uinfo = MSG_ID(notif, sel_registerName("userInfo"));
    Class clsDev = objc_getClass("BluetoothDevice");
    id dev = n31_bt_extract_device(obj, clsDev);
    if (!dev) dev = n31_bt_extract_device(uinfo, clsDev);
    if (!dev) dev = obj;
    const char *ocls = obj ? class_getName(object_getClass(obj)) : "nil";
    const char *dcls = dev ? class_getName(object_getClass(dev)) : "nil";
    Class clsBM = objc_getClass("BluetoothManager");
    id bm = clsBM ? MSG_ID((id)clsBM, sel_registerName("sharedInstance")) : NULL;
    const char *act = "log";
    if (bm && dev && nname) {
        if (strstr(nname, "PINRequest") != NULL) {
            SEL sPin = sel_registerName("setPincode:forDevice:");
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sPin)) {
                ((void (*)(id, SEL, id, id))objc_msgSend)(bm, sPin, nsstr("0000"), dev);
                act = "pin=0000";
            }
        } else if (strstr(nname, "Confirmation") != NULL || strstr(nname, "Comparision") != NULL) {
            SEL sAcc = sel_registerName("acceptSSP:forDevice:");
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sAcc)) {
                ((void (*)(id, SEL, int, id))objc_msgSend)(bm, sAcc, 0, dev);
                act = "acceptSSP=0";
            }
        }
    }
    char buf[224];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    snprintf(buf, sizeof(buf), "[N31-BT-PAIR] notif=%s obj=%s dev=%p(%s) act=%s",
             nname ? nname : "?", ocls ? ocls : "?", (void *)dev, dcls ? dcls : "?", act);
    n31_klog(buf);
}

static void n31_bt_ensure_pair_observer(void) {
    if (n31_bt_pair_obs) return;
    Class nsObj = objc_getClass("NSObject");
    if (!nsObj) return;
    Class cls = objc_getClass("N31BtPairObserver");
    if (!cls) {
        cls = objc_allocateClassPair(nsObj, "N31BtPairObserver", 0);
        if (!cls) return;
        class_addMethod(cls, sel_registerName("onBtPairNotif:"), (IMP)n31_bt_pair_handle_notif, "v@:@");
        objc_registerClassPair(cls);
    }
    id obs = MSG_ID((id)cls, sel_registerName("alloc"));
    if (obs) obs = MSG_ID(obs, sel_registerName("init"));
    if (!obs) return;
    n31_bt_pair_obs = obs;
    Class clsNC = objc_getClass("NSNotificationCenter");
    id nc = clsNC ? MSG_ID((id)clsNC, sel_registerName("defaultCenter")) : NULL;
    if (!nc) return;
    static const char *kBtNotifs[] = {
        "BluetoothPairingUserConfirmationNotification",
        "BluetoothPairingUserNumericComparisionNotification",
        "BluetoothPairingPINRequestNotification",
        "BluetoothPairingPassKeyDisplayNotification",
        "BluetoothPairingPINResultSuccessNotification",
        "BluetoothPairingPINResultFailedNotification",
        NULL
    };
    SEL sAdd = sel_registerName("addObserver:selector:name:object:");
    SEL sCb = sel_registerName("onBtPairNotif:");
    for (int i = 0; kBtNotifs[i]; i++) {
        ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, sAdd, obs, sCb, nsstr(kBtNotifs[i]), NULL);
    }
}

static void n31_ctl_sb_tick(id self, SEL _cmd, id timer) {
    (void)self; (void)_cmd; (void)timer;
    if (gHasSBMainWorkspace && !gN31MainWorkspaceStarted) return;
    char buf[280];
    if (n31_ctl_read(buf, sizeof(buf)) <= 0) return;
    unsigned int seq = 0;
    const char *p = buf;
    while (*p >= '0' && *p <= '9') {
        seq = seq * 10u + (unsigned int)(*p - '0');
        p++;
    }
    if (*p != ':' || seq == 0 || seq == gN31CtlLastSeq) return;
    gN31CtlLastSeq = seq;
    p++;
    while (*p == ' ') p++;
    if (strncmp(p, "LAUNCH ", 7) == 0) {
        n31_ctl_exec_launch(seq, p + 7);
    } else if (strcmp(p, "HOME") == 0) {
        n31_ctl_exec_home(seq);
    } else if (strcmp(p, "UNLOCK") == 0) {
        n31_ctl_exec_unlock(seq);
    } else if (strcmp(p, "KILLALL") == 0) {
        n31_ctl_exec_kill(seq, NULL);
    } else if (strncmp(p, "KILL ", 5) == 0) {
        n31_ctl_exec_kill(seq, p + 5);
    } else if (strcmp(p, "STATUS") == 0) {
        n31_ctl_exec_status(seq);
    } else if (strcmp(p, "LISTAPPS") == 0) {
        n31_ctl_exec_listapps(seq);
    } else if (strcmp(p, "POWERDOWN") == 0) {
        n31_ctl_exec_powerdown(seq);
    } else if (strcmp(p, "BT ON") == 0 || strcmp(p, "BT STATUS") == 0 || strcmp(p, "BT ACCEPT") == 0) {
        int do_on = (strcmp(p, "BT ON") == 0);
        int do_acc = (strcmp(p, "BT ACCEPT") == 0);
        void *h = dlopen("/System/Library/PrivateFrameworks/BluetoothManager.framework/BluetoothManager", 1);
        (void)h;
        if (do_on || do_acc) n31_bt_ensure_pair_observer();
        Class clsBM = objc_getClass("BluetoothManager");
        id bm = clsBM ? MSG_ID((id)clsBM, sel_registerName("sharedInstance")) : NULL;
        int pwr = -1, en = -1, disc = -1, npaired = -1, acc_cnt = 0;
        if (bm) {
            if (do_on) {
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setPowered:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setPowered:"), 1);
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setEnabled:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setEnabled:"), 1);
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setConnectable:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setConnectable:"), 1);
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setDiscoverable:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setDiscoverable:"), 1);
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setDevicePairingEnabled:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setDevicePairingEnabled:"), 1);
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setDeviceScanningEnabled:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setDeviceScanningEnabled:"), 1);
            }
            if (do_acc) {
                if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("setDevicePairingEnabled:")))
                    ((void (*)(id, SEL, BOOL))objc_msgSend)(bm, sel_registerName("setDevicePairingEnabled:"), 1);
            }
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("powered")))
                pwr = MSG_BOOL(bm, sel_registerName("powered")) ? 1 : 0;
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("enabled")))
                en = MSG_BOOL(bm, sel_registerName("enabled")) ? 1 : 0;
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("isDiscoverable")))
                disc = MSG_BOOL(bm, sel_registerName("isDiscoverable")) ? 1 : 0;
            if (MSG_BOOL1(bm, sel_registerName("respondsToSelector:"), (id)sel_registerName("pairedDevices"))) {
                id pd = MSG_ID(bm, sel_registerName("pairedDevices"));
                npaired = pd ? (int)MSG_UINT(pd, sel_registerName("count")) : 0;
            }
        }
        char bbuf[176];
        extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
        snprintf(bbuf, sizeof(bbuf), "[N31-BT-CTL] seq=%u cmd=%s bm=%d pwr=%d en=%d disc=%d paired=%d acc=%d",
                 seq, p, bm ? 1 : 0, pwr, en, disc, npaired, acc_cnt);
        n31_klog(bbuf);
    } else if (strncmp(p, "UI ", 3) == 0) {
        const char *sub = p + 3;
        int (*fn_open)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
        long (*fn_write)(int, const void *, unsigned long) = (long (*)(int, const void *, unsigned long))dlsym((void *)-2, "write");
        int (*fn_close)(int) = (int (*)(int))dlsym((void *)-2, "close");
        int (*fn_chmod)(const char *, unsigned short) = (int (*)(const char *, unsigned short))dlsym((void *)-2, "chmod");
        if (fn_open && fn_write && fn_close) {
            int fd = fn_open("/var/tmp/n31_ui_cmd", 0x0601 /* O_WRONLY|O_CREAT|O_TRUNC */, 0666);
            if (fd >= 0) {
                char msg[280];
                extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
                int n = snprintf(msg, sizeof(msg), "%u:%s\n", seq, sub);
                if (n > 0) (void)fn_write(fd, msg, (unsigned long)n);
                fn_close(fd);
                if (fn_chmod) fn_chmod("/var/tmp/n31_ui_cmd", 0666);
            }
        }
    } else if (strncmp(p, "PREFS ", 6) == 0) {
        const char *pane = p + 6;
        int (*fn_open)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
        long (*fn_write)(int, const void *, unsigned long) = (long (*)(int, const void *, unsigned long))dlsym((void *)-2, "write");
        int (*fn_close)(int) = (int (*)(int))dlsym((void *)-2, "close");
        if (fn_open && fn_write && fn_close) {
            int fd = fn_open("/tmp/n31_prefs_nav", 0x0601 /* O_WRONLY|O_CREAT|O_TRUNC */, 0644);
            if (fd >= 0) {
                size_t l = 0; while (pane[l]) l++;
                (void)fn_write(fd, pane, l);
                fn_close(fd);
            }
        }
        n31_ctl_exec_launch(seq, "com.apple.Preferences");
    }
}

/* ---- Programmatic in-app UI automation (TREE / TAB / NAV / ROW / BTN / SEG / SW / BACK) ---- */
static unsigned int n31_ui_last_seq = 0;

static void n31_ui_extract_label(id v, char *out, size_t cap) {
    out[0] = '\0';
    if (!v || cap < 2) return;
    SEL sels[4] = {
        sel_registerName("text"),
        sel_registerName("currentTitle"),
        sel_registerName("title"),
        sel_registerName("accessibilityLabel")
    };
    for (int i = 0; i < 4; i++) {
        if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sels[i])) {
            id s = MSG_ID(v, sels[i]);
            SEL sU8 = sel_registerName("UTF8String");
            if (s && MSG_BOOL1(s, sel_registerName("respondsToSelector:"), (id)sU8)) {
                const char *u = MSG_CSTR(s, sU8);
                if (u && u[0]) {
                    size_t k = 0;
                    while (u[k] && k + 1 < cap) {
                        char c = u[k];
                        out[k++] = (c == '\n' || c == '\r') ? ' ' : c;
                    }
                    out[k] = '\0';
                    return;
                }
            }
        }
    }
}

static void n31_ui_dump_view(id v, int depth, int *budget) {
    if (!v || depth > 9 || *budget <= 0) return;
    (*budget)--;
    const char *cname = class_getName(object_getClass(v));
    CGRect fr = msg_rect(v, sFrame);
    int hid = MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("isHidden"))
              ? (MSG_BOOL(v, sel_registerName("isHidden")) ? 1 : 0) : 0;
    char lbl[48];
    n31_ui_extract_label(v, lbl, sizeof(lbl));
    char line[220];
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
    snprintf(line, sizeof(line), "[N31-UI-TREE] d=%d %s f=(%.0f,%.0f,%.0f,%.0f) h=%d t=\"%s\"",
             depth, cname ? cname : "?",
             (double)fr.origin.x, (double)fr.origin.y,
             (double)fr.size.w, (double)fr.size.h, hid, lbl);
    n31_klog(line);
    id subs = MSG_ID(v, sSubviews);
    if (!subs) return;
    unsigned cnt = MSG_UINT(subs, sCount);
    for (unsigned i = 0; i < cnt && *budget > 0; i++)
        n31_ui_dump_view(MSG_ID_UINT(subs, sObjAtIdx, i), depth + 1, budget);
}

static id n31_ui_find_view_by_class(id v, const char *cls_name, int depth) {
    if (!v || depth > 12) return NULL;
    if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("isHidden")) &&
        MSG_BOOL(v, sel_registerName("isHidden")))
        return NULL;
    Class target = objc_getClass(cls_name);
    if (target && MSG_BOOL1(v, sel_registerName("isKindOfClass:"), (id)target))
        return v;
    id subs = MSG_ID(v, sSubviews);
    if (!subs) return NULL;
    unsigned cnt = MSG_UINT(subs, sCount);
    /* Search deepest/frontmost (reverse order) first so active pushed/modal views win */
    for (int i = (int)cnt - 1; i >= 0; i--) {
        id hit = n31_ui_find_view_by_class(MSG_ID_UINT(subs, sObjAtIdx, (unsigned)i), cls_name, depth + 1);
        if (hit) return hit;
    }
    return NULL;
}

static id n31_ui_find_control_by_text(id v, const char *needle, int depth) {
    if (!v || depth > 12) return NULL;
    if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("isHidden")) &&
        MSG_BOOL(v, sel_registerName("isHidden")))
        return NULL;
    Class ctrlCls = objc_getClass("UIControl");
    if (ctrlCls && MSG_BOOL1(v, sel_registerName("isKindOfClass:"), (id)ctrlCls)) {
        char lbl[64];
        n31_ui_extract_label(v, lbl, sizeof(lbl));
        const char *cname = class_getName(object_getClass(v));
        if ((lbl[0] && strstr(lbl, needle)) || (cname && strstr(cname, needle)))
            return v;
    }
    id subs = MSG_ID(v, sSubviews);
    if (!subs) return NULL;
    unsigned cnt = MSG_UINT(subs, sCount);
    for (int i = (int)cnt - 1; i >= 0; i--) {
        id hit = n31_ui_find_control_by_text(MSG_ID_UINT(subs, sObjAtIdx, (unsigned)i), needle, depth + 1);
        if (hit) return hit;
    }
    return NULL;
}

static id n31_ui_find_vc_for_view(id v, const char *vc_cls_name) {
    Class want = objc_getClass(vc_cls_name);
    if (!v || !want) return NULL;
    SEL sNext = sel_registerName("nextResponder");
    id cur = v;
    for (int step = 0; step < 24 && cur; step++) {
        if (MSG_BOOL1(cur, sel_registerName("isKindOfClass:"), (id)want))
            return cur;
        if (!MSG_BOOL1(cur, sel_registerName("respondsToSelector:"), (id)sNext))
            break;
        cur = MSG_ID(cur, sNext);
    }
    return NULL;
}

static void n31_ui_exec_cmd(id app, id win, unsigned int seq, const char *cmd) {
    int ok = 0;
    char detail[64];
    detail[0] = '\0';
    extern int snprintf(char *str, unsigned long size, const char *fmt, ...);

    if (strcmp(cmd, "TREE") == 0) {
        id wins = app ? MSG_ID(app, sel_registerName("windows")) : NULL;
        int budget = 90;
        if (wins) {
            unsigned nw = MSG_UINT(wins, sCount);
            for (unsigned i = 0; i < nw && budget > 0; i++)
                n31_ui_dump_view(MSG_ID_UINT(wins, sObjAtIdx, i), 0, &budget);
            ok = 1;
        } else if (win) {
            n31_ui_dump_view(win, 0, &budget);
            ok = 1;
        }
    } else if (strncmp(cmd, "TAB ", 4) == 0) {
        int idx = 0;
        const char *q = cmd + 4;
        while (*q >= '0' && *q <= '9') { idx = idx * 10 + (*q - '0'); q++; }
        id tb = n31_ui_find_view_by_class(win, "UITabBar", 0);
        id tbc = tb ? n31_ui_find_vc_for_view(tb, "UITabBarController") : NULL;
        if (!tbc && win && MSG_BOOL1(win, sel_registerName("respondsToSelector:"), (id)sel_registerName("rootViewController"))) {
            id rvc = MSG_ID(win, sel_registerName("rootViewController"));
            Class clsTBC = objc_getClass("UITabBarController");
            if (rvc && clsTBC && MSG_BOOL1(rvc, sel_registerName("isKindOfClass:"), (id)clsTBC))
                tbc = rvc;
        }
        if (tbc) {
            ((void (*)(id, SEL, unsigned))objc_msgSend)(tbc, sel_registerName("setSelectedIndex:"), (unsigned)idx);
            ok = 1;
            snprintf(detail, sizeof(detail), "tbc=%d", idx);
        } else if (tb) {
            id items = MSG_ID(tb, sel_registerName("items"));
            if (items && (unsigned)idx < MSG_UINT(items, sCount)) {
                id item = MSG_ID_UINT(items, sObjAtIdx, (unsigned)idx);
                MSG_VOID1(tb, sel_registerName("setSelectedItem:"), item);
                id del = MSG_ID(tb, sel_registerName("delegate"));
                SEL sDid = sel_registerName("tabBar:didSelectItem:");
                if (del && MSG_BOOL1(del, sel_registerName("respondsToSelector:"), (id)sDid))
                    ((void (*)(id, SEL, id, id))objc_msgSend)(del, sDid, tb, item);
                ok = 1;
                snprintf(detail, sizeof(detail), "tb=%d", idx);
            }
        }
    } else if (strncmp(cmd, "NAV ", 4) == 0) {
        int is_right = (strcmp(cmd + 4, "right") == 0);
        id nb = n31_ui_find_view_by_class(win, "UINavigationBar", 0);
        if (nb) {
            id top = MSG_ID(nb, sel_registerName("topItem"));
            id bbi = top ? MSG_ID(top, sel_registerName(is_right ? "rightBarButtonItem" : "leftBarButtonItem")) : NULL;
            if (bbi) {
                id tgt = MSG_ID(bbi, sel_registerName("target"));
                SEL act = (SEL)MSG_ID(bbi, sel_registerName("action"));
                if (tgt && act) {
                    ((void (*)(id, SEL, id))objc_msgSend)(tgt, act, bbi);
                    ok = 1;
                    snprintf(detail, sizeof(detail), "bbi_%s", is_right ? "right" : "left");
                }
            }
            if (!ok) {
                /* Fallback for iOS 2/3 UINavigationButton subviews (e.g. Clock '+' button) */
                id subs = MSG_ID(nb, sSubviews);
                id best = NULL;
                float bestX = is_right ? -1.0f : 9999.0f;
                if (subs) {
                    unsigned nc = MSG_UINT(subs, sCount);
                    for (unsigned i = 0; i < nc; i++) {
                        id sv = MSG_ID_UINT(subs, sObjAtIdx, i);
                        if (!sv || !is_kind_of(sv, "UIControl")) continue;
                        CGRect f = msg_rect(sv, sFrame);
                        if ((is_right && f.origin.x > bestX) || (!is_right && f.origin.x < bestX)) {
                            bestX = f.origin.x;
                            best = sv;
                        }
                    }
                }
                if (best) {
                    ((void (*)(id, SEL, unsigned))objc_msgSend)(best, sel_registerName("sendActionsForControlEvents:"), 64u);
                    ok = 1;
                    snprintf(detail, sizeof(detail), "navbtn_%s", is_right ? "right" : "left");
                }
            }
        }
    } else if (strncmp(cmd, "ROW ", 4) == 0) {
        int sec = 0, row = 0, by_vis = 0;
        const char *q = cmd + 4;
        if (*q == 'V' && q[1] == ' ') {
            by_vis = 1;
            q += 2;
            while (*q >= '0' && *q <= '9') { row = row * 10 + (*q - '0'); q++; }
        } else {
            while (*q >= '0' && *q <= '9') { sec = sec * 10 + (*q - '0'); q++; }
            while (*q == ' ') q++;
            while (*q >= '0' && *q <= '9') { row = row * 10 + (*q - '0'); q++; }
        }
        id tv = n31_ui_find_view_by_class(win, "UITableView", 0);
        Class clsIP = objc_getClass("NSIndexPath");
        if (tv && clsIP) {
            id ip = NULL;
            if (by_vis) {
                id vis = MSG_ID(tv, sel_registerName("indexPathsForVisibleRows"));
                unsigned vc = vis ? MSG_UINT(vis, sCount) : 0;
                if ((unsigned)row < vc) {
                    ip = MSG_ID_UINT(vis, sObjAtIdx, (unsigned)row);
                    sec = MSG_INT(ip, sel_registerName("section"));
                    row = MSG_INT(ip, sel_registerName("row"));
                }
            } else {
                ip = ((id (*)(id, SEL, int, int))objc_msgSend)(
                    (id)clsIP, sel_registerName("indexPathForRow:inSection:"), row, sec);
            }
            if (ip) {
                id del = MSG_ID(tv, sel_registerName("delegate"));
                SEL sWill = sel_registerName("tableView:willSelectRowAtIndexPath:");
                if (del && MSG_BOOL1(del, sel_registerName("respondsToSelector:"), (id)sWill)) {
                    id rip = ((id (*)(id, SEL, id, id))objc_msgSend)(del, sWill, tv, ip);
                    if (rip) ip = rip;
                }
                ((void (*)(id, SEL, id, BOOL, int))objc_msgSend)(
                    tv, sel_registerName("selectRowAtIndexPath:animated:scrollPosition:"), ip, 0, 0);
                SEL sDid = sel_registerName("tableView:didSelectRowAtIndexPath:");
                int nsec = MSG_INT(tv, sel_registerName("numberOfSections"));
                int nrows = (sec < nsec) ? ((int (*)(id, SEL, int))objc_msgSend)(
                    tv, sel_registerName("numberOfRowsInSection:"), sec) : -1;
                const char *dcls = del ? class_getName(object_getClass(del)) : "nil";
                if (del && MSG_BOOL1(del, sel_registerName("respondsToSelector:"), (id)sDid)) {
                    ((void (*)(id, SEL, id, id))objc_msgSend)(del, sDid, tv, ip);
                    ok = 1;
                    snprintf(detail, sizeof(detail), "row=%d:%d/%d:%d del=%s",
                             sec, row, nsec, nrows, dcls ? dcls : "?");
                }
            }
        } else {
            /* iOS 1-3 UIPreferencesTable / UITable fallback (e.g., Settings on iOS 2/3) */
            id pt = n31_ui_find_view_by_class(win, "UIPreferencesTable", 0);
            if (!pt) pt = n31_ui_find_view_by_class(win, "UITable", 0);
            if (pt) {
                int flat_row = row;
                SEL sGrp = sel_registerName("tableRowForRow:inGroup:");
                if (MSG_BOOL1(pt, sel_registerName("respondsToSelector:"), (id)sGrp)) {
                    flat_row = ((int (*)(id, SEL, int, int))objc_msgSend)(pt, sGrp, row, sec);
                }
                SEL sSel = sel_registerName("selectRow:byExtendingSelection:withFade:");
                if (MSG_BOOL1(pt, sel_registerName("respondsToSelector:"), (id)sSel)) {
                    ((void (*)(id, SEL, int, BOOL, BOOL))objc_msgSend)(pt, sSel, flat_row, 0, 0);
                    ok = 1;
                    snprintf(detail, sizeof(detail), "pt=%d:%d->%d", sec, row, flat_row);
                }
            }
        }
    } else if (strncmp(cmd, "BTN ", 4) == 0) {
        const char *arg = cmd + 4;
        id ctrl = NULL;
        if (arg[0] == '#' && arg[1] >= '0' && arg[1] <= '9') {
            int want_idx = 0;
            const char *q = arg + 1;
            while (*q >= '0' && *q <= '9') { want_idx = want_idx * 10 + (*q - '0'); q++; }
            /* Find Nth visible UIControl in view tree (for icon-only buttons like Voice Memos Record) */
            id stack[64];
            int sp = 0, seen = 0;
            Class ctrlCls = objc_getClass("UIControl");
            if (win) stack[sp++] = win;
            while (sp > 0 && !ctrl) {
                id v = stack[--sp];
                if (!v) continue;
                if (MSG_BOOL1(v, sel_registerName("respondsToSelector:"), (id)sel_registerName("isHidden")) &&
                    MSG_BOOL(v, sel_registerName("isHidden")))
                    continue;
                if (ctrlCls && MSG_BOOL1(v, sel_registerName("isKindOfClass:"), (id)ctrlCls)) {
                    if (seen == want_idx) { ctrl = v; break; }
                    seen++;
                }
                id subs = MSG_ID(v, sSubviews);
                if (subs) {
                    unsigned nc = MSG_UINT(subs, sCount);
                    for (int i = (int)nc - 1; i >= 0 && sp < 64; i--)
                        stack[sp++] = MSG_ID_UINT(subs, sObjAtIdx, (unsigned)i);
                }
            }
        } else {
            ctrl = n31_ui_find_control_by_text(win, arg, 0);
        }
        if (ctrl) {
            ((void (*)(id, SEL, unsigned))objc_msgSend)(
                ctrl, sel_registerName("sendActionsForControlEvents:"), 64u /* TouchUpInside */);
            ok = 1;
            snprintf(detail, sizeof(detail), "btn=%s", arg);
        }
    } else if (strncmp(cmd, "SEG ", 4) == 0) {
        int idx = 0;
        const char *q = cmd + 4;
        while (*q >= '0' && *q <= '9') { idx = idx * 10 + (*q - '0'); q++; }
        id sc = n31_ui_find_view_by_class(win, "UISegmentedControl", 0);
        if (sc) {
            ((void (*)(id, SEL, int))objc_msgSend)(sc, sel_registerName("setSelectedSegmentIndex:"), idx);
            ((void (*)(id, SEL, unsigned))objc_msgSend)(sc, sel_registerName("sendActionsForControlEvents:"), 4096u);
            ok = 1;
            snprintf(detail, sizeof(detail), "seg=%d", idx);
        }
    } else if (strncmp(cmd, "SW ", 3) == 0) {
        int val = (cmd[3] != '0') ? 1 : 0;
        id sw = n31_ui_find_view_by_class(win, "UISwitch", 0);
        if (sw) {
            ((void (*)(id, SEL, BOOL, BOOL))objc_msgSend)(sw, sel_registerName("setOn:animated:"), (BOOL)val, 0);
            ((void (*)(id, SEL, unsigned))objc_msgSend)(sw, sel_registerName("sendActionsForControlEvents:"), 4096u);
            ok = 1;
            snprintf(detail, sizeof(detail), "sw=%d", val);
        }
    } else if (strcmp(cmd, "BACK") == 0) {
        id nb = n31_ui_find_view_by_class(win, "UINavigationBar", 0);
        id nc = nb ? n31_ui_find_vc_for_view(nb, "UINavigationController") : NULL;
        if (nc) {
            id popped = ((id (*)(id, SEL, BOOL))objc_msgSend)(nc, sel_registerName("popViewControllerAnimated:"), 0);
            ok = (popped != NULL) ? 1 : 0;
            snprintf(detail, sizeof(detail), "pop=%d", ok);
        }
        if (!ok && nb) {
            /* Try left/Cancel bar button on modal sheet */
            id top = MSG_ID(nb, sel_registerName("topItem"));
            id bbi = top ? MSG_ID(top, sel_registerName("leftBarButtonItem")) : NULL;
            if (!bbi && top) bbi = MSG_ID(top, sel_registerName("rightBarButtonItem"));
            if (bbi) {
                id tgt = MSG_ID(bbi, sel_registerName("target"));
                SEL act = (SEL)MSG_ID(bbi, sel_registerName("action"));
                if (tgt && act) {
                    ((void (*)(id, SEL, id))objc_msgSend)(tgt, act, bbi);
                    ok = 1;
                    snprintf(detail, sizeof(detail), "modal_bbi");
                }
            }
        }
    } else if (strcmp(cmd, "PLAY") == 0) {
        Class clsMP = objc_getClass("MPMusicPlayerController");
        Class clsMQ = objc_getClass("MPMediaQuery");
        if (clsMP && clsMQ) {
            id mp = NULL;
            if (MSG_BOOL1((id)clsMP, sel_registerName("respondsToSelector:"), (id)sel_registerName("iPodMusicPlayer")))
                mp = MSG_ID((id)clsMP, sel_registerName("iPodMusicPlayer"));
            else if (MSG_BOOL1((id)clsMP, sel_registerName("respondsToSelector:"), (id)sel_registerName("systemMusicPlayer")))
                mp = MSG_ID((id)clsMP, sel_registerName("systemMusicPlayer"));
            id q = MSG_BOOL1((id)clsMQ, sel_registerName("respondsToSelector:"), (id)sel_registerName("songsQuery"))
                ? MSG_ID((id)clsMQ, sel_registerName("songsQuery")) : NULL;
            if (mp && q) {
                id items = MSG_ID(q, sel_registerName("items"));
                unsigned cnt = items ? MSG_UINT(items, sel_registerName("count")) : 0;
                if (cnt > 0) {
                    ((void (*)(id, SEL, id))objc_msgSend)(mp, sel_registerName("setQueueWithQuery:"), q);
                    ((void (*)(id, SEL))objc_msgSend)(mp, sel_registerName("play"));
                    ok = 1;
                    snprintf(detail, sizeof(detail), "songs=%u", cnt);
                } else {
                    snprintf(detail, sizeof(detail), "songs=0");
                }
            }
        }
        if (!ok) {
            Class clsAV = objc_getClass("MPAVController");
            id av = clsAV ? MSG_ID((id)clsAV, sel_registerName("sharedInstance")) : NULL;
            if (av && MSG_BOOL1(av, sel_registerName("respondsToSelector:"), (id)sel_registerName("play"))) {
                ((void (*)(id, SEL))objc_msgSend)(av, sel_registerName("play"));
                ok = 1;
                snprintf(detail, sizeof(detail), "av_play");
            }
        }
    } else if (strcmp(cmd, "MEDIA") == 0) {
        Class clsAV = objc_getClass("MPAVController");
        id av = clsAV ? MSG_ID((id)clsAV, sel_registerName("sharedInstance")) : NULL;
        int st = -1;
        const char *ps = "nil", *es = "nil", *us = "nil";
        if (av) {
            if (MSG_BOOL1(av, sel_registerName("respondsToSelector:"), (id)sel_registerName("state")))
                st = MSG_INT(av, sel_registerName("state"));
            id it = MSG_BOOL1(av, sel_registerName("respondsToSelector:"), (id)sel_registerName("currentItem"))
                ? MSG_ID(av, sel_registerName("currentItem")) : NULL;
            if (it) {
                id p = MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("path"))
                    ? MSG_ID(it, sel_registerName("path")) : NULL;
                if (p) ps = MSG_CSTR(p, sel_registerName("UTF8String"));
                id u = MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("url"))
                    ? MSG_ID(it, sel_registerName("url")) : NULL;
                if (u) {
                    id ustr = MSG_ID(u, sel_registerName("description"));
                    if (ustr) us = MSG_CSTR(ustr, sel_registerName("UTF8String"));
                }
                id err = MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("itemError"))
                    ? MSG_ID(it, sel_registerName("itemError")) : NULL;
                if (err) {
                    id estr = MSG_ID(err, sel_registerName("description"));
                    if (estr) es = MSG_CSTR(estr, sel_registerName("UTF8String"));
                }
                id pi = MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("playerItem"))
                    ? MSG_ID(it, sel_registerName("playerItem")) : NULL;
                int aload = MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("isAssetLoaded"))
                    ? MSG_INT(it, sel_registerName("isAssetLoaded")) : -1;
                id ass = (aload > 0 && MSG_BOOL1(it, sel_registerName("respondsToSelector:"), (id)sel_registerName("asset")))
                    ? MSG_ID(it, sel_registerName("asset")) : NULL;
                if (pi) {
                    int pist = MSG_BOOL1(pi, sel_registerName("respondsToSelector:"), (id)sel_registerName("status"))
                        ? MSG_INT(pi, sel_registerName("status")) : -1;
                    id pierr = MSG_BOOL1(pi, sel_registerName("respondsToSelector:"), (id)sel_registerName("error"))
                        ? MSG_ID(pi, sel_registerName("error")) : NULL;
                    const char *pies = "nil";
                    if (pierr) {
                        id ps2 = MSG_ID(pierr, sel_registerName("description"));
                        if (ps2) pies = MSG_CSTR(ps2, sel_registerName("UTF8String"));
                    }
                    char plog[224];
                    snprintf(plog, sizeof(plog), "[N31-MEDIA] it=%s aload=%d ass=%p pi=%p pi_st=%d pi_err=%.110s",
                             class_getName(object_getClass(it)), aload, ass, pi, pist, pies ? pies : "?");
                    n31_klog(plog);
                } else {
                    char plog[224];
                    snprintf(plog, sizeof(plog), "[N31-MEDIA] it=%s aload=%d ass=%p pi=nil",
                             class_getName(object_getClass(it)), aload, ass);
                    n31_klog(plog);
                }
            }
            id fdr = MSG_BOOL1(av, sel_registerName("respondsToSelector:"), (id)sel_registerName("feeder"))
                ? MSG_ID(av, sel_registerName("feeder")) : NULL;
            if (fdr) {
                unsigned icnt = MSG_BOOL1(fdr, sel_registerName("respondsToSelector:"), (id)sel_registerName("itemCount"))
                    ? MSG_UINT(fdr, sel_registerName("itemCount")) : 9999;
                char flog[160];
                snprintf(flog, sizeof(flog), "[N31-MEDIA] feeder=%s itemCount=%u",
                         class_getName(object_getClass(fdr)), icnt);
                n31_klog(flog);
            }
            id avp = MSG_BOOL1(av, sel_registerName("respondsToSelector:"), (id)sel_registerName("avPlayer"))
                ? MSG_ID(av, sel_registerName("avPlayer")) : NULL;
            if (avp) {
                int avst = MSG_BOOL1(avp, sel_registerName("respondsToSelector:"), (id)sel_registerName("status"))
                    ? MSG_INT(avp, sel_registerName("status")) : -1;
                float avrate = MSG_BOOL1(avp, sel_registerName("respondsToSelector:"), (id)sel_registerName("rate"))
                    ? ((float (*)(id, SEL))objc_msgSend)(avp, sel_registerName("rate")) : -1.0f;
                id avci = MSG_BOOL1(avp, sel_registerName("respondsToSelector:"), (id)sel_registerName("currentItem"))
                    ? MSG_ID(avp, sel_registerName("currentItem")) : NULL;
                id avits = MSG_BOOL1(avp, sel_registerName("respondsToSelector:"), (id)sel_registerName("items"))
                    ? MSG_ID(avp, sel_registerName("items")) : NULL;
                unsigned avic = avits ? MSG_UINT(avits, sel_registerName("count")) : 0;
                id averr = MSG_BOOL1(avp, sel_registerName("respondsToSelector:"), (id)sel_registerName("error"))
                    ? MSG_ID(avp, sel_registerName("error")) : NULL;
                const char *aves = "nil";
                if (averr) {
                    id as2 = MSG_ID(averr, sel_registerName("description"));
                    if (as2) aves = MSG_CSTR(as2, sel_registerName("UTF8String"));
                }
                char alog[224];
                snprintf(alog, sizeof(alog), "[N31-MEDIA] avp=%s st=%d rate=%d ci=%p items=%u err=%.90s",
                         class_getName(object_getClass(avp)), avst, (int)(avrate * 100), avci, avic, aves ? aves : "?");
                n31_klog(alog);
            }
            char mlog[224];
            snprintf(mlog, sizeof(mlog), "[N31-MEDIA] st=%d p=%.180s", st, ps ? ps : "?");
            n31_klog(mlog);
            snprintf(mlog, sizeof(mlog), "[N31-MEDIA] u=%.190s", us ? us : "?");
            n31_klog(mlog);
            snprintf(mlog, sizeof(mlog), "[N31-MEDIA] e=%.190s", es ? es : "?");
            n31_klog(mlog);
            ok = 1;
            snprintf(detail, sizeof(detail), "st=%d", st);
        }
    } else if (strcmp(cmd, "ROUTES") == 0) {
        Class clsSC = objc_getClass("AVSystemController");
        id sc = clsSC ? MSG_ID((id)clsSC, sel_registerName("sharedAVSystemController")) : NULL;
        if (sc) {
            SEL sAttr = sel_registerName("attributeForKey:");
            static const char *const keys[4] = {
                "AVSystemController_AudioInputAvailableAttribute",
                "AVSystemController_HeadphoneJackIsConnectedAttribute",
                "AVSystemController_AudioRouteAttribute",
                "AVSystemController_PickableRoutesAttribute",
            };
            for (int i = 0; i < 4; i++) {
                id v = MSG_ID1(sc, sAttr, nsstr(keys[i]));
                id d = v ? MSG_ID(v, sel_registerName("description")) : NULL;
                const char *s = d ? MSG_CSTR(d, sel_registerName("UTF8String")) : "nil";
                char rlog[224];
                snprintf(rlog, sizeof(rlog), "[N31-ROUTE] %s=%.150s", keys[i] + 19, s ? s : "?");
                n31_klog(rlog);
            }
            ok = 1;
            snprintf(detail, sizeof(detail), "sc=1");
        }
    }

    char logbuf[224];
    snprintf(logbuf, sizeof(logbuf), "[N31-UI-ACK] seq=%u bid=%s cmd=%s ok=%d %s",
             seq, gN31TestBid[0] ? gN31TestBid : "?", cmd, ok, detail);
    n31_klog(logbuf);
}

static void n31_ui_poll_cmd(id app, id win) {
    if (!app || !win) return;
    SEL sState = sel_registerName("applicationState");
    if (MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sState)) {
        if (MSG_INT(app, sState) != 0 /* UIApplicationStateActive */) return;
    }
    int (*fn_open)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
    long (*fn_read)(int, void *, unsigned long) = (long (*)(int, void *, unsigned long))dlsym((void *)-2, "read");
    int (*fn_close)(int) = (int (*)(int))dlsym((void *)-2, "close");
    int (*fn_unlink)(const char *) = (int (*)(const char *))dlsym((void *)-2, "unlink");
    if (!fn_open || !fn_read || !fn_close) return;
    int fd = fn_open("/var/tmp/n31_ui_cmd", 0 /* O_RDONLY */);
    if (fd < 0) return;
    char buf[280];
    long nr = fn_read(fd, buf, sizeof(buf) - 1);
    fn_close(fd);
    if (nr <= 0) return;
    buf[nr] = '\0';
    while (nr > 0 && (buf[nr - 1] == '\n' || buf[nr - 1] == '\r')) buf[--nr] = '\0';
    unsigned int seq = 0;
    const char *p = buf;
    while (*p >= '0' && *p <= '9') { seq = seq * 10u + (unsigned int)(*p - '0'); p++; }
    if (*p != ':' || seq == 0 || seq == n31_ui_last_seq) return;
    n31_ui_last_seq = seq;
    if (fn_unlink) fn_unlink("/var/tmp/n31_ui_cmd");
    p++;
    while (*p == ' ') p++;
    n31_ui_exec_cmd(app, win, seq, p);
}

static void n31_ctl_app_ready_tick(id self, SEL _cmd, id timer) {
    (void)self; (void)_cmd; (void)timer;
    id app = n31_shared_application();
    id win = NULL;
    if (app && MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sel_registerName("keyWindow")))
        win = MSG_ID(app, sel_registerName("keyWindow"));
    if (!win && app && MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sel_registerName("windows"))) {
        id wins = MSG_ID(app, sel_registerName("windows"));
        if (wins && MSG_UINT(wins, sCount) > 0)
            win = MSG_ID_UINT(wins, sObjAtIdx, 0);
    }
    if (!win) {
        Class clsWin = objc_getClass("UIWindow");
        if (clsWin && MSG_BOOL1((id)clsWin, sel_registerName("respondsToSelector:"), (id)sel_registerName("keyWindow")))
            win = MSG_ID((id)clsWin, sel_registerName("keyWindow"));
    }
    if (gN31AppReadyLogged) {
        n31_ui_poll_cmd(app, win);
        return;
    }
    gN31AppReadyTries++;
    unsigned subsCount = 0;
    float ww = 0.0f, wh = 0.0f;
    if (win) {
        CGRect wf = msg_rect(win, sFrame);
        ww = wf.size.w; wh = wf.size.h;
        id subs = MSG_ID(win, sSubviews);
        if (subs) subsCount = MSG_UINT(subs, sCount);
    }
    if ((win && ww > 10.0f && wh > 10.0f && subsCount > 0) || gN31AppReadyTries >= 12) {
        gN31AppReadyLogged = 1;
        char logbuf[224];
        extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
        snprintf(logbuf, sizeof(logbuf), "[N31-APP-READY] bid=%s pid=%d win=%.0fx%.0f subs=%u tries=%d",
                 gN31TestBid[0] ? gN31TestBid : "?", n31_getpid_dyn(),
                 (double)ww, (double)wh, subsCount, gN31AppReadyTries);
        n31_klog(logbuf);
        if (strcmp(gN31TestBid, "com.apple.Preferences") == 0) {
            int (*fn_open)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
            long (*fn_read)(int, void *, unsigned long) = (long (*)(int, void *, unsigned long))dlsym((void *)-2, "read");
            int (*fn_close)(int) = (int (*)(int))dlsym((void *)-2, "close");
            int (*fn_unlink)(const char *) = (int (*)(const char *))dlsym((void *)-2, "unlink");
            if (fn_open && fn_read && fn_close) {
                int fd = fn_open("/tmp/n31_prefs_nav", 0 /* O_RDONLY */);
                if (fd >= 0) {
                    char pane[64];
                    long nr = fn_read(fd, pane, sizeof(pane) - 1);
                    fn_close(fd);
                    if (fn_unlink) fn_unlink("/tmp/n31_prefs_nav");
                    if (nr > 0) {
                        pane[nr] = '\0';
                        while (nr > 0 && (pane[nr - 1] == '\n' || pane[nr - 1] == '\r' || pane[nr - 1] == ' '))
                            pane[--nr] = '\0';
                        register_app_scaling_controller();
                        Class targetCls = NULL;
                        if (strcmp(pane, "zoom") == 0) targetCls = objc_getClass("N31AppScalingController");
                        else if (strcmp(pane, "advanced") == 0) targetCls = objc_getClass("N31AdvancedController");
                        if (targetCls && app) {
                            id root = MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sel_registerName("rootController"))
                                ? MSG_ID(app, sel_registerName("rootController")) : NULL;
                            if (!root && win && MSG_BOOL1(win, sel_registerName("respondsToSelector:"), (id)sel_registerName("rootViewController")))
                                root = MSG_ID(win, sel_registerName("rootViewController"));
                            id vc = MSG_ID(MSG_ID((id)targetCls, sel_registerName("alloc")), sel_registerName("init"));
                            if (root && vc) {
                                SEL sPush = sel_registerName("pushController:");
                                SEL sPushVC = sel_registerName("pushViewController:animated:");
                                if (MSG_BOOL1(root, sel_registerName("respondsToSelector:"), (id)sPush)) {
                                    MSG_VOID1(root, sPush, vc);
                                    n31_klog("[N31-PREFS-NAV] pushed via pushController:");
                                } else if (MSG_BOOL1(root, sel_registerName("respondsToSelector:"), (id)sPushVC)) {
                                    ((void (*)(id, SEL, id, BOOL))objc_msgSend)(root, sPushVC, vc, 0);
                                    n31_klog("[N31-PREFS-NAV] pushed via pushViewController:animated:");
                                }
                            }
                        }
                    }
                }
            }
        }
        /* Keep timer alive after ready so programmatic UI automation commands execute */
    }
}

static void n31_bg_exit_tick(id self, SEL _cmd, id timer) {
    (void)self; (void)_cmd;
    if (timer) MSG_VOID(timer, sel_registerName("invalidate"));
    id app = n31_shared_application();
    if (!app) return;
    SEL sState = sel_registerName("applicationState");
    if (MSG_BOOL1(app, sel_registerName("respondsToSelector:"), (id)sState)) {
        int st = MSG_INT(app, sState);
        if (st != 2 /* UIApplicationStateBackground */) return;
    }
    /* Free 8-18 MiB DRAM on 64 MiB N31 while keeping the app icon & snapshot
     * intact inside the iOS 4+ multitasking switcher! */
    void (*fn_exit)(int) = (void (*)(int))dlsym((void *)-2, "_exit");
    if (fn_exit) fn_exit(0);
}

static void n31_did_enter_bg_notif(id self, SEL _cmd, id notif) {
    (void)_cmd; (void)notif;
    Class clsTimer = objc_getClass("NSTimer");
    if (!clsTimer || !self) return;
    SEL sSched = sel_registerName("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:");
    ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(
        (id)clsTimer, sSched, 0.85, self, sel_registerName("bgExitTick:"), NULL, 0);
}

static void n31_cf_sb_tick_cb(void *timer, void *info) {
    (void)timer; (void)info;
    n31_ctl_sb_tick(gN31TestCtlSingleton, NULL, NULL);
}

static void n31_cf_app_ready_cb(void *timer, void *info) {
    (void)timer; (void)info;
    n31_ctl_app_ready_tick(gN31TestCtlSingleton, NULL, NULL);
}

static void n31_schedule_cf_timer(double interval, void (*cb)(void *, void *)) {
    typedef void *(*fn_rl_t)(void);
    typedef double (*fn_now_t)(void);
    typedef void *(*fn_tcreate_t)(void *, double, double, unsigned long, long, void (*)(void *, void *), void *);
    typedef void (*fn_tadd_t)(void *, void *, void *);
    fn_rl_t fn_main = (fn_rl_t)dlsym((void *)-2, "CFRunLoopGetMain");
    if (!fn_main) fn_main = (fn_rl_t)dlsym((void *)-2, "CFRunLoopGetCurrent");
    fn_now_t fn_now = (fn_now_t)dlsym((void *)-2, "CFAbsoluteTimeGetCurrent");
    fn_tcreate_t fn_cr = (fn_tcreate_t)dlsym((void *)-2, "CFRunLoopTimerCreate");
    fn_tadd_t fn_add = (fn_tadd_t)dlsym((void *)-2, "CFRunLoopAddTimer");
    void **pMode = (void **)dlsym((void *)-2, "kCFRunLoopCommonModes");
    if (!pMode) pMode = (void **)dlsym((void *)-2, "kCFRunLoopDefaultMode");
    if (fn_main && fn_now && fn_cr && fn_add && pMode && *pMode) {
        void *rl = fn_main();
        void *tm = fn_cr(NULL, fn_now() + interval, interval, 0, 0, cb, NULL);
        if (rl && tm) fn_add(rl, tm, *pMode);
    }
}

static void n31_install_test_ctl(const char *bid) {
    static int installed = 0;
    if (installed) return;
    installed = 1;
    if (bid) {
        size_t i = 0;
        while (bid[i] && i + 1 < sizeof(gN31TestBid)) { gN31TestBid[i] = bid[i]; i++; }
        gN31TestBid[i] = '\0';
    }
    Class clsObj = objc_getClass("NSObject");
    Class clsTimer = objc_getClass("NSTimer");
    if (!clsObj || !clsTimer) return;
    Class clsCtl = objc_getClass("N31TestCtl");
    if (!clsCtl) {
        clsCtl = objc_allocateClassPair(clsObj, "N31TestCtl", 0);
        if (clsCtl) {
            class_addMethod(clsCtl, sel_registerName("sbTick:"), (IMP)n31_ctl_sb_tick, "v@:@");
            class_addMethod(clsCtl, sel_registerName("appReadyTick:"), (IMP)n31_ctl_app_ready_tick, "v@:@");
            class_addMethod(clsCtl, sel_registerName("didEnterBg:"), (IMP)n31_did_enter_bg_notif, "v@:@");
            class_addMethod(clsCtl, sel_registerName("bgExitTick:"), (IMP)n31_bg_exit_tick, "v@:@");
            objc_registerClassPair(clsCtl);
        }
    }
    if (!clsCtl) return;
    gN31TestCtlSingleton = MSG_ID(MSG_ID((id)clsCtl, sel_registerName("alloc")), sel_registerName("init"));
    if (!gN31TestCtlSingleton) return;

    if (bid && strcmp(bid, "com.apple.springboard") == 0) {
        char logbuf[192];
        extern int snprintf(char *str, unsigned long size, const char *fmt, ...);
        snprintf(logbuf, sizeof(logbuf), "[N31-SB-READY] pid=%d real=%.0fx%.0f native=%d",
                 n31_getpid_dyn(), (double)gRealW, (double)gRealH, gNativeMode);
        n31_klog(logbuf);
        /* Always use CFRunLoopGetMain + kCFRunLoopCommonModes so SpringBoard ctl polling
         * never stalls during modal transitions, animations, or runloop mode changes. */
        n31_schedule_cf_timer(0.25, n31_cf_sb_tick_cb);
    } else if (bid && bid[0]) {
        n31_schedule_cf_timer(0.35, n31_cf_app_ready_cb);
        /* iOS 4+ Background RAM Preservation: keep multitasking switcher UI & snapshots,
         * but exit non-audio backgrounded apps cleanly 0.85s after entering background so
         * 64 MiB DRAM stays fast and responsive across unlimited app launches! */
        int keep_bg_audio = (strcmp(bid, "com.apple.mobileipod") == 0 ||
                             strcmp(bid, "com.apple.Music") == 0 ||
                             strcmp(bid, "com.apple.VoiceMemos") == 0);
        if (!keep_bg_audio && objc_getClass("UIPeripheralHostView")) {
            Class clsNC = objc_getClass("NSNotificationCenter");
            id nc = clsNC ? MSG_ID((id)clsNC, sel_registerName("defaultCenter")) : NULL;
            if (nc) {
                ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(
                    nc, sel_registerName("addObserver:selector:name:object:"),
                    gN31TestCtlSingleton, sel_registerName("didEnterBg:"),
                    nsstr("UIApplicationDidEnterBackgroundNotification"), NULL);
            }
        }
    }
}

static void n31_install_global_system_hooks(const char *bid) {
    static int done = 0;
    if (done) return;
    done = 1;

    /* Screenshot Mode: UIDevice battery hooks in ALL apps (both native and scaled modes) */
    if (objc_getClass("UIDevice")) {
        gOrigUIDevBattLevel = swizzle_inst("UIDevice", "batteryLevel", (IMP)hook_uidev_batt_level);
        gOrigUIDevBattState = swizzle_inst("UIDevice", "batteryState", (IMP)hook_uidev_batt_state);
    }

    if (bid && strcmp(bid, "com.apple.springboard") == 0) {
        /* ALWAYS clear legacy SBDontLockEver=YES from com.apple.springboard.plist so
         * Power-button sleep/dim works on ALL iOS releases; Skip Lock Screen is handled
         * cleanly via wake auto-unlock (hook_away_undim / hook_ios7_turn_on_screen). */
        Class udCls = objc_getClass("NSUserDefaults");
        if (udCls) {
            id ud = MSG_ID((id)udCls, sel_registerName("standardUserDefaults"));
            if (ud) {
                MSG_VOID1(ud, sel_registerName("removeObjectForKey:"), nsstr("SBDontLockEver"));
                (void)MSG_BOOL(ud, sel_registerName("synchronize"));
            }
        }
        if (!objc_getClass("SBLockScreenManager")) {
            gOrigAwayLock         = swizzle_inst("SBAwayController", "lock", (IMP)hook_away_lock);
            gOrigAwayUnderLock    = swizzle_inst("SBAwayController", "_lock", (IMP)hook_away_under_lock);
            gOrigAwaySetLocked    = swizzle_inst("SBAwayController", "setLocked:", (IMP)hook_away_set_locked);
            gOrigAwayUndim        = swizzle_inst("SBAwayController", "undimScreen", (IMP)hook_away_undim);
            gOrigAwayUndimU       = swizzle_inst("SBAwayController", "_undimScreen", (IMP)hook_away_undim_u);
            gOrigAwayFrontLocked4 = swizzle_inst("SBAwayController", "frontLocked:withAnimation:automatically:disableLockSound:", (IMP)hook_away_front_locked4);
            gOrigAwayFrontLocked3 = swizzle_inst("SBAwayController", "frontLocked:animate:automatically:", (IMP)hook_away_front_locked3);
            if (objc_getClass("SBDeviceLockController")) {
                gOrigDevLocked          = swizzle_inst("SBDeviceLockController", "isDeviceLocked", (IMP)hook_dev_locked);
                gOrigDevBlocked         = swizzle_inst("SBDeviceLockController", "isBlocked", (IMP)hook_dev_blocked);
                gOrigDevLockedOrBlocked = swizzle_inst("SBDeviceLockController", "isDeviceLockedOrBlocked", (IMP)hook_dev_locked_or_blocked);
                gOrigDevPasscode        = swizzle_inst("SBDeviceLockController", "isPasswordProtected", (IMP)hook_dev_passcode);
            } else {
                /* iOS 4/5: device-lock & passcode methods live directly on SBAwayController */
                gOrigDevLocked          = swizzle_inst("SBAwayController", "isDeviceLocked", (IMP)hook_dev_locked);
                gOrigDevBlocked         = swizzle_inst("SBAwayController", "isBlocked", (IMP)hook_dev_blocked);
                gOrigDevLockedOrBlocked = swizzle_inst("SBAwayController", "isDeviceLockedOrBlocked", (IMP)hook_dev_locked_or_blocked);
                gOrigDevPasscode        = swizzle_inst("SBAwayController", "isPasswordProtected", (IMP)hook_dev_passcode);
            }
        }
        if (objc_getClass("SBLockScreenManager")) {
            gOrigIOS7LockUI               = swizzle_inst("SBLockScreenManager", "lockUIFromSource:withOptions:", (IMP)hook_ios7_lock_ui);
            gOrigIOS7IsUILocked           = swizzle_inst("SBLockScreenManager", "isUILocked", (IMP)hook_ios7_is_ui_locked);
            gOrigIOS7TurnOnScreen         = swizzle_inst("SBBacklightController", "turnOnScreenFullyWithBacklightSource:", (IMP)hook_ios7_turn_on_screen);
            if (!gOrigIOS7TurnOnScreen)
                gOrigIOS7TurnOnScreen     = swizzle_inst("SBBacklightController", "_undimFromSource:", (IMP)hook_ios7_turn_on_screen);
            gOrigIOS7DevPasscodeLocked    = swizzle_inst("SBDeviceLockController", "isPasscodeLocked", (IMP)hook_ios7_dev_passcode_locked);
            gOrigIOS7DevPasscodeOrBlocked = swizzle_inst("SBDeviceLockController", "isPasscodeLockedOrBlocked", (IMP)hook_ios7_dev_passcode_or_blocked);
            gOrigIOS7DevHasPasscode       = swizzle_inst("SBDeviceLockController", "deviceHasPasscodeSet", (IMP)hook_ios7_dev_has_passcode);
            if (objc_getClass("SBFDeviceLockController")) {
                gOrigSBFDevPasscodeLocked    = swizzle_inst("SBFDeviceLockController", "isPasscodeLocked", (IMP)hook_sbf_dev_passcode_locked);
                gOrigSBFDevPasscodeOrBlocked = swizzle_inst("SBFDeviceLockController", "isPasscodeLockedOrBlocked", (IMP)hook_sbf_dev_passcode_or_blocked);
                gOrigSBFDevHasPasscode       = swizzle_inst("SBFDeviceLockController", "deviceHasPasscodeSet", (IMP)hook_sbf_dev_has_passcode);
            }
            if (objc_getClass("SBFUserAuthenticationController")) {
                gOrigSBFUserAuthHasPasscode  = swizzle_inst("SBFUserAuthenticationController", "hasPasscodeSet", (IMP)hook_sbf_userauth_has_passcode);
                gOrigSBFUserAuthIsAuth       = swizzle_inst("SBFUserAuthenticationController", "isAuthenticated", (IMP)hook_sbf_userauth_is_auth);
                gOrigSBFUserAuthIsAuthCached = swizzle_inst("SBFUserAuthenticationController", "isAuthenticatedCached", (IMP)hook_sbf_userauth_is_auth_cached);
            }
        }
        /* Status Bar: iOS 7-10 "iPod" carrier label + Screenshot Mode (iOS 1-10, both native & scaled) */
        if (objc_getClass("SBStatusBarStateAggregator")) {
            gOrigAggUpdateSvc    = swizzle_inst("SBStatusBarStateAggregator", "_updateServiceItem", (IMP)hook_agg_update_svc);
            gOrigAggUpdateSig    = swizzle_inst("SBStatusBarStateAggregator", "_updateSignalStrengthItem", (IMP)hook_agg_update_sig);
            gOrigAggUpdateTime   = swizzle_inst("SBStatusBarStateAggregator", "_updateTimeItems", (IMP)hook_agg_update_time);
            gOrigAggUpdateBatt   = swizzle_inst("SBStatusBarStateAggregator", "_updateBatteryItems", (IMP)hook_agg_update_batt);
            gOrigAggEndCoal      = swizzle_inst("SBStatusBarStateAggregator", "endCoalescentBlock", (IMP)hook_agg_end_coal);
            gOrigAggShouldNotChg = swizzle_inst("SBStatusBarStateAggregator", "_shouldShowNotChargingItem", (IMP)hook_agg_should_not_chg);
        }
        if (objc_getClass("SBStatusBarDataManager")) {
            gOrigDMgrPostData     = swizzle_inst("SBStatusBarDataManager", "_postData", (IMP)hook_dmgr_post_data);
            gOrigDMgrUpdateSvc    = swizzle_inst("SBStatusBarDataManager", "_updateServiceItem", (IMP)hook_dmgr_update_svc);
            gOrigDMgrUpdateSig    = swizzle_inst("SBStatusBarDataManager", "_updateSignalStrengthItem", (IMP)hook_dmgr_update_sig);
            gOrigDMgrShouldNotChg = swizzle_inst("SBStatusBarDataManager", "_shouldShowNotChargingItem", (IMP)hook_dmgr_should_not_chg);
        }
        if (objc_getClass("SBStatusBarTimeView")) {
            gOrigSBTimeTile = swizzle_inst("SBStatusBarTimeView", "tile", (IMP)hook_sb_time_tile);
        }
        if (objc_getClass("SBUIController")) {
            gOrigUIBattPct        = swizzle_inst("SBUIController", "batteryCapacityAsPercentage", (IMP)hook_ui_batt_pct);
            gOrigUIBattCurvedPct  = swizzle_inst("SBUIController", "curvedBatteryCapacityAsPercentage", (IMP)hook_ui_batt_curved_pct);
            gOrigUIBattCapF       = swizzle_inst("SBUIController", "batteryCapacity", (IMP)hook_ui_batt_cap_f);
            gOrigUIIsOnAC         = swizzle_inst("SBUIController", "isOnAC", (IMP)hook_ui_is_on_ac);
            gOrigUIIsCharging     = swizzle_inst("SBUIController", "isBatteryCharging", (IMP)hook_ui_is_charging);
            gOrigUIIsChargingSys  = swizzle_inst("SBUIController", "isBatteryChargingSystem", (IMP)hook_ui_is_charging_sys);
        }
        void *(*fn_darwin_ctr)(void) = (void *(*)(void))dlsym((void *)-2, "CFNotificationCenterGetDarwinNotifyCenter");
        void (*fn_add_obs)(void *, const void *, void *, void *, const void *, int) =
            (void (*)(void *, const void *, void *, void *, const void *, int))dlsym((void *)-2, "CFNotificationCenterAddObserver");
        if (fn_darwin_ctr && fn_add_obs) {
            void *ctr = fn_darwin_ctr();
            if (ctr) {
                fn_add_obs(ctr, (const void *)0x4e333153u, (void *)n31_screenshot_mode_notify_cb,
                           (void *)nsstr("com.n31.screenshotmode"), NULL, 4 /* DeliverImmediately */);
            }
        }
    }
    if (bid && strcmp(bid, "com.apple.VoiceMemos") == 0 && !objc_getClass("SBLockScreenManager")) {
        /* Voice Memos runs in N31_SCALE_STRETCH mode, so install CALayer.setMask: no-op globally
         * BEFORE n31_ui_setup_once() returns early for scaled-window apps! */
        n31_orig_layer_set_mask = swizzle_inst("CALayer", "setMask:", (IMP)n31_hook_vm_layer_set_mask);
    }
    n31_install_test_ctl(bid);
}

static void n31_ui_setup_once(void) {
    if (gDidSetup) return;
    gDidSetup = 1;

    Class clsScreen = objc_getClass("UIScreen");
    /* Note: iPhone OS 1.x has no UIScreen (uses UIHardware); do NOT return early! */

    sBounds          = sel_registerName("bounds");
    sFrame           = sel_registerName("frame");
    gClsUIView       = objc_getClass("UIView");
    /* iPhone OS 1.x UIView uses position/setPosition: instead of center/setCenter:! */
    sCenter          = (gClsUIView && !class_getInstanceMethod(gClsUIView, sel_registerName("center")))
                       ? sel_registerName("position") : sel_registerName("center");
    sSetCenter       = (gClsUIView && !class_getInstanceMethod(gClsUIView, sel_registerName("setCenter:")))
                       ? sel_registerName("setPosition:") : sel_registerName("setCenter:");
    sSetFrame        = sel_registerName("setFrame:");
    sSetBounds       = sel_registerName("setBounds:");
    sSetTransform    = sel_registerName("setTransform:");
    sSuperview       = sel_registerName("superview");
    sSubviews        = sel_registerName("subviews");
    sWindow          = sel_registerName("window");
    sCount           = sel_registerName("count");
    sObjAtIdx        = sel_registerName("objectAtIndex:");
    sConvertRectFrom = sel_registerName("convertRect:fromView:");
    sSetClipsToBounds = sel_registerName("setClipsToBounds:");
    sSetContentMode   = sel_registerName("setContentMode:");
    sImageView        = sel_registerName("imageView");
    sAreAnimationsEnabled = sel_registerName("areAnimationsEnabled");
    sSetAnimationsEnabled = sel_registerName("setAnimationsEnabled:");

    const char *bid = NULL;
    Class clsBundle = objc_getClass("NSBundle");
    if (clsBundle) {
        id mb = MSG_ID((id)clsBundle, sel_registerName("mainBundle"));
        if (mb) {
            id bidObj = MSG_ID(mb, sel_registerName("bundleIdentifier"));
            if (bidObj) bid = MSG_CSTR(bidObj, sel_registerName("UTF8String"));
        }
    }

    int force240 = 0;
    if (!clsScreen) {
        /* iPhone OS 1.x (no UIScreen): native 240x432 display */
        gRealW = 240.0f;
        gRealH = 432.0f;
    } else {
        id mainScreen = MSG_ID((id)clsScreen, sel_registerName("mainScreen"));
        if (!mainScreen) {
            n31_install_global_system_hooks(bid);
            return;
        }
        CGRect sb = msg_rect(mainScreen, sBounds);
        if (sb.size.w >= 300.0f || sb.size.w < 100.0f) {
            /* iPhone OS 2.x hardcodes UIScreen.bounds to 320x480 even on a 240x432 display.
             * When N31_NATIVE_240=1 is set and screen reports 320x480 (not 320x576 scaled mode),
             * override UIScreen.bounds / applicationFrame to 240x432 for native Category A apps! */
            const char *env240 = getenv("N31_NATIVE_240");
            if (env240 && env240[0] == '1' && sb.size.w > 315.0f && sb.size.w < 325.0f &&
                sb.size.h > 475.0f && sb.size.h < 485.0f) {
                force240 = 1;
                gRealW = 240.0f;
                gRealH = 432.0f;
            } else {
                /* Running in 320x576 scaled mode: skip 240px layout tweaks, but ALWAYS install
                 * keybag/passcode bypass, Skip Lock Screen, Screenshot Mode, and N31TestCtl! */
                gRealW = sb.size.w;
                gRealH = sb.size.h;
                n31_install_global_system_hooks(bid);
                return;
            }
        } else {
            gRealW = sb.size.w; /* 240.0 */
            gRealH = sb.size.h; /* 432.0 */
        }
    }

    gNativeMode = 1;
    n31_install_global_system_hooks(bid);

    gScaleWindowMode = classify_bundle_id(bid);
    printf("N31UI: active bid=%s real=%.0fx%.0f mode=%d force240=%d\n",
           bid ? bid : "?", (double)gRealW, (double)gRealH, gScaleWindowMode, force240);

    /* iOS 7/8/9/10: ensure frosted-glass blur hooks are installed. */
    install_ios7_blur_hooks();

    if (gScaleWindowMode != 0) {
        gOrigScreenBounds       = swizzle_inst("UIScreen", "bounds", (IMP)hook_screen_bounds);
        gOrigScreenAppFrame     = swizzle_inst("UIScreen", "applicationFrame", (IMP)hook_screen_appframe);
        (void)swizzle_inst("UIScreen", "_referenceBounds", (IMP)hook_screen_bounds);
        (void)swizzle_inst("UIScreen", "_boundsForInterfaceOrientation:", (IMP)hook_screen_bounds_orient);
        (void)swizzle_cls("UIHardware", "fullScreenApplicationContentRect", (IMP)hook_screen_appframe);
        (void)swizzle_cls("UIHardware", "mainScreenSize", (IMP)hook_hardware_screen_size);
        gOrigWindowInitFrame       = swizzle_inst("UIWindow", "initWithFrame:", (IMP)hook_win_initframe);
        gOrigWindowInitContentRect = swizzle_inst("UIWindow", "initWithContentRect:", (IMP)hook_win_initcontentrect);
        gOrigWindowSetFrame        = swizzle_inst("UIWindow", "setFrame:", (IMP)hook_win_setframe);
        gOrigWindowLayout          = swizzle_inst("UIWindow", "layoutSubviews", (IMP)hook_win_layout);
        gOrigWindowMakeKey         = swizzle_inst("UIWindow", "makeKeyAndVisible", (IMP)hook_win_makekey);
        gOrigWindowOrderFront      = swizzle_inst("UIWindow", "orderFront:", (IMP)hook_win_orderfront);
        gOrigWindowMakeKeyOrderFront = swizzle_inst("UIWindow", "makeKeyAndOrderFront:", (IMP)hook_win_makekey_orderfront);
        /* In More Compatible mode (native 240 width, scaled height), keep 240px keyboard/alert hooks! */
        if (gScaleWindowMode != N31_SCALE_COMPAT)
            return;
    }

    if (force240) {
        gOrigScreenBounds   = swizzle_inst("UIScreen", "bounds", (IMP)hook_screen_bounds_240);
        gOrigScreenAppFrame = swizzle_inst("UIScreen", "applicationFrame", (IMP)hook_screen_appframe_240);
    }

    gOrigPeriphLayout        = swizzle_inst("UIPeripheralHostView", "layoutSubviews", (IMP)hook_periph_layout);
    gOrigPeriphSetFrame      = swizzle_inst("UIPeripheralHostView", "setFrame:", (IMP)hook_periph_setframe);
    gOrigPeriphSetCenter     = swizzle_inst("UIPeripheralHostView", "setCenter:", (IMP)hook_periph_setcenter);
    gOrigPeriphSetTransform  = swizzle_inst("UIPeripheralHostView", "setTransform:", (IMP)hook_periph_settransform);
    gOrigInputSetLayout      = swizzle_inst("UIInputSetHostView", "layoutSubviews", (IMP)hook_inputset_layout);
    gOrigInputSetSetFrame    = swizzle_inst("UIInputSetHostView", "setFrame:", (IMP)hook_inputset_setframe);
    gOrigInputSetSetCenter   = swizzle_inst("UIInputSetHostView", "setCenter:", (IMP)hook_inputset_setcenter);
    gOrigInputSetSetTransform = swizzle_inst("UIInputSetHostView", "setTransform:", (IMP)hook_inputset_settransform);
    gOrigKbdLayout         = swizzle_inst("UIKeyboard", "layoutSubviews", (IMP)hook_kbd_layout);
    gOrigSBDevLockLayout   = swizzle_inst("SBDeviceLockView", "layoutSubviews", (IMP)hook_sbdevlock_layout);
    gOrigSBUIPasscodeLayout = swizzle_inst("SBUIPasscodeLockViewBase", "layoutSubviews", (IMP)hook_sbuipasscode_layout);
    gOrigDevicePINLayout   = swizzle_inst("DevicePINPane", "layoutSubviews", (IMP)hook_devicepin_layout);
    gOrigTPPhonePadLayout  = swizzle_inst("TPPhonePad", "layoutSubviews", (IMP)hook_tp_phonepad_layout);
    if (!objc_getClass("UIPeripheralHostView")) {
        gOrigKbdSetFrame     = swizzle_inst("UIKeyboard", "setFrame:", (IMP)hook_kbd_setframe);
        gOrigKbdSetCenter    = swizzle_inst("UIKeyboard", "setCenter:", (IMP)hook_kbd_setcenter);
        gOrigKbdSetTransform = swizzle_inst("UIKeyboard", "setTransform:", (IMP)hook_kbd_settransform);
    }
    gOrigKBKeyViewInit     = swizzle_inst("UIKBKeyView", "initWithFrame:keyboard:key:state:", (IMP)hook_kb_keyview_init);
    gOrigKBRomanActivate     = swizzle_inst("UIKeyboardLayoutRoman", "activateCompositeKey:", (IMP)hook_kb_roman_activate);
    gOrigKBRomanShowVariants = swizzle_inst("UIKeyboardLayoutRoman", "showPopupVariantsForKey:", (IMP)hook_kb_roman_show_variants);
    gOrigKBRomanDeactivate   = swizzle_inst("UIKeyboardLayoutRoman", "deactivateActiveKeys", (IMP)hook_kb_roman_deactivate);

    gOrigAlertLayout        = swizzle_inst("UIAlertView", "layoutSubviews", (IMP)hook_alert_layout);
    gOrigAlertLayoutMethod  = swizzle_inst("UIAlertView", "layout", (IMP)hook_alert_layout_method);
    gOrigAlertLayoutAnim    = swizzle_inst("UIAlertView", "layoutAnimated:", (IMP)hook_alert_layout_anim);
    gOrigAlertLayoutPopup   = swizzle_inst("UIAlertView", "_layoutPopupAlertWithOrientation:animated:", (IMP)hook_alert_layout_popup);
    gOrigAlertDidMoveToWin  = swizzle_inst("UIAlertView", "didMoveToWindow", (IMP)hook_alert_did_move_to_win);
    gOrigAlertPopoutDidStop = swizzle_inst("UIAlertView", "_popoutAnimationDidStop:finished:", (IMP)hook_alert_popout_did_stop);
    gOrigAlertSetTransform  = swizzle_inst("UIAlertView", "setTransform:", (IMP)hook_alert_set_transform);
    gOrigAlertSetCenter     = swizzle_inst("UIAlertView", "setCenter:", (IMP)hook_alert_set_center);

    gOrigModalLayout        = swizzle_inst("UIModalView", "layoutSubviews", (IMP)hook_modal_layout);
    gOrigModalLayoutMethod  = swizzle_inst("UIModalView", "layout", (IMP)hook_modal_layout_method);
    gOrigModalLayoutAnim    = swizzle_inst("UIModalView", "layoutAnimated:", (IMP)hook_modal_layout_anim);
    gOrigModalLayoutPopup   = swizzle_inst("UIModalView", "_layoutPopupAlertWithOrientation:animated:", (IMP)hook_modal_layout_popup);
    gOrigModalDidMoveToWin  = swizzle_inst("UIModalView", "didMoveToWindow", (IMP)hook_modal_did_move_to_win);
    gOrigModalPopoutDidStop = swizzle_inst("UIModalView", "_popoutAnimationDidStop:finished:", (IMP)hook_modal_popout_did_stop);
    gOrigModalSetTransform  = swizzle_inst("UIModalView", "setTransform:", (IMP)hook_modal_set_transform);
    gOrigModalSetCenter     = swizzle_inst("UIModalView", "setCenter:", (IMP)hook_modal_set_center);
    gOrigAlertWinSetFrame   = swizzle_inst("_UIAlertOverlayWindow", "setFrame:", (IMP)hook_alert_win_set_frame);
    gOrigAlertWinMakeKey    = swizzle_inst("_UIAlertOverlayWindow", "makeKeyWindow", (IMP)hook_alert_win_make_key);
    gOrigSheetLayout       = swizzle_inst("UIActionSheet", "layoutSubviews", (IMP)hook_sheet_layout);
    gOrigSheetSetTransform = swizzle_inst("UIActionSheet", "setTransform:", (IMP)hook_sheet_set_transform);
    gOrigAlertCtrlViewLayout = swizzle_inst("_UIAlertControllerView", "layoutSubviews", (IMP)hook_alert_ctrl_view_layout);
    gOrigPickerLayout      = swizzle_inst("UIPickerView", "layoutSubviews", (IMP)hook_picker_layout);
    gOrigDatePickerInit    = swizzle_inst("UIDatePicker", "initWithFrame:", (IMP)hook_datepicker_init);
    gOrigDatePickerLayout  = swizzle_inst("UIDatePicker", "layoutSubviews", (IMP)hook_datepicker_layout);

    if (bid && strcmp(bid, "com.apple.mobileslideshow") == 0) {
        (void)dlopen("/System/Library/PrivateFrameworks/PhotoLibrary.framework/PhotoLibrary", 1);
        n31_install_pl_hooks_if_loaded();
    }

    if (bid && strcmp(bid, "com.apple.mobilenotes") == 0) {
        n31_orig_notes_bg_layout  = swizzle_inst("NotesBackgroundView", "layoutSubviews", (IMP)n31_hook_notes_bg_layout);
        n31_orig_notes_nav_layout = swizzle_inst("NoteNavigationView", "layoutSubviews", (IMP)n31_hook_notes_nav_layout);
    }

    if (bid && strcmp(bid, "com.apple.mobilecal") == 0) {
        n31_orig_cal_banner_layout = swizzle_inst("CalendarDayBanner", "layoutSubviews", (IMP)n31_hook_cal_banner_layout);
    }

    if (bid && strcmp(bid, "com.apple.mobiletimer") == 0) {
        n31_orig_wc_cell_layout    = swizzle_inst("WorldClockCell", "layoutSubviews", (IMP)n31_hook_wc_cell_layout);
        n31_orig_lap_ctrl_layout   = swizzle_inst("LapControl", "layoutSubviews", (IMP)n31_hook_lap_ctrl_layout);
        n31_orig_timer_pref_layout = swizzle_inst("TimerPreferenceCell", "layoutSubviews", (IMP)n31_hook_timer_pref_layout);
        n31_orig_mt_table_layout   = swizzle_inst("UITableView", "layoutSubviews", (IMP)n31_hook_mt_table_layout);
    }

    /* Install toolbar/button-bar fit globally for ALL native 240px apps (Safari, Maps, Photos,
     * Notes, Mail, Calendar, iPod, etc.) so rightmost buttons never clip or overlap! */
    if (bid && strcmp(bid, "com.apple.Maps") == 0) gIsMapsApp = 1;
    gOrigSafariToolbarLayout = swizzle_inst("UIToolbar", "layoutSubviews", (IMP)hook_safari_toolbar_layout);
    gOrigToolbarSetItems     = swizzle_inst("UIToolbar", "setItems:animated:", (IMP)hook_toolbar_set_items);
    gOrigButtonBarLayout     = swizzle_inst("UIButtonBar", "layoutSubviews", (IMP)hook_button_bar_layout);
    if (bid && strcmp(bid, "com.apple.mobilesafari") == 0) {
        gOrigSafariAddrLayout = swizzle_inst("AddressView", "layoutSubviews", (IMP)hook_safari_addr_layout);
        if (!gOrigSafariAddrLayout)
            gOrigSafariAddrLayout = swizzle_inst("BrowserHeaderView", "layoutSubviews", (IMP)hook_safari_addr_layout);
    }

    if (bid && strcmp(bid, "com.apple.MobileSMS") == 0) {
        gOrigCKEntryLayout = swizzle_inst("CKMessageEntryView", "layoutSubviews", (IMP)hook_ck_entry_layout);
    }

    if (bid && strcmp(bid, "com.apple.Preferences") == 0) {
        /* Hook PhotoLibrary lazily ONLY when Wallpaper picker loads it (saves ~1.5s & ~8 MiB on Settings launch!) */
        gOrigBundleLoad = swizzle_inst("NSBundle", "load", (IMP)hook_bundle_load);
        /* Inject native "Zoom" & "Advanced" panes into Settings! */
        register_app_scaling_controller();
        gOrigPrefsSpecifiers = swizzle_inst("PrefsListController", "specifiers", (IMP)hook_prefs_specifiers);
        if (!gOrigPrefsSpecifiers) {
            (void)dlopen("/System/Library/PrivateFrameworks/PreferencesUI.framework/PreferencesUI", 1);
            gOrigPrefsSpecifiers = swizzle_inst("PSUIPrefsListController", "specifiers", (IMP)hook_prefs_specifiers);
        }
        /* Direct AppleARMBacklight write on iOS 2/3 Settings -> Brightness slider changes */
        gOrigPrefsSetBacklightVal = swizzle_inst("PrefsRootController", "setBacklightValue:specifier:", (IMP)hook_prefs_set_backlight_val);
        if (!gOrigPrefsSetBacklightVal)
            gOrigPrefsSetBacklightVal = swizzle_inst("PrefsListController", "setBacklightValue:specifier:", (IMP)hook_prefs_set_backlight_val);
        if (!gOrigPrefsSetBacklightVal)
            gOrigPrefsSetBacklightVal = swizzle_inst("PSRootController", "setBacklightValue:specifier:", (IMP)hook_prefs_set_backlight_val);
        if (!gOrigPrefsSetBacklightVal)
            gOrigPrefsSetBacklightVal = swizzle_inst("BrightnessPrefController", "setBacklightValue:specifier:", (IMP)hook_prefs_set_backlight_val);
    }

    if (bid && (strcmp(bid, "com.apple.mobileipod") == 0 ||
                strcmp(bid, "com.apple.Music") == 0)) {
        gOrigMPTransSizeThatFits = swizzle_inst("MPPortraitTransportControls", "sizeThatFits:", (IMP)hook_mp_trans_size_that_fits);
        gOrigMPTransLayout       = swizzle_inst("MPPortraitTransportControls", "layoutSubviews", (IMP)hook_mp_trans_layout);
        if (!gOrigMPTransLayout) {
            gOrigMPTransSizeThatFits = swizzle_inst("IUPortraitTransportControls", "sizeThatFits:", (IMP)hook_mp_trans_size_that_fits);
            gOrigMPTransLayout       = swizzle_inst("IUPortraitTransportControls", "layoutSubviews", (IMP)hook_mp_trans_layout);
        }
        if (!gOrigMPTransLayout) {
            gOrigMPTransLayout       = swizzle_inst("MPTransportControls", "layoutSubviews", (IMP)hook_mp_trans_layout);
        }
        gOrigMPVolViewLayout = swizzle_inst("MPVolumeView", "layoutSubviews", (IMP)hook_mp_volview_layout);
        /* Disable 60 FPS Music Now Playing marquee scrolling on 240px screen: prevents
         * backboardd from burning 75-80% CPU / 1400 MBX scenes/10s and starving mediaserverd! */
        (void)swizzle_inst("MPPlaybackTitlesView", "setMarqueeScrollingActive:", (IMP)hook_mp_marquee_noop_bool);
        (void)swizzle_inst("MPScrollingTitlesView", "_updateMarqueeView", (IMP)hook_mp_marquee_noop);
        (void)swizzle_inst("UILabel", "setMarqueeRunning:", (IMP)hook_mp_marquee_noop_bool);
        (void)swizzle_inst("UILabel", "setMarqueeEnabled:", (IMP)hook_mp_marquee_noop_bool);
        if (strcmp(bid, "com.apple.mobileipod") == 0) {
            gOrigNPPortraitLoad      = swizzle_inst("NowPlayingPortraitViewController", "loadView", (IMP)hook_np_portrait_load);
            gOrigNPPortraitAppear    = swizzle_inst("NowPlayingPortraitViewController", "viewWillAppear:", (IMP)hook_np_portrait_appear);
            if (!gOrigNPPortraitLoad) {
                gOrigNPPortraitLoad   = swizzle_inst("IUNowPlayingPortraitViewController", "loadView", (IMP)hook_np_portrait_load);
                gOrigNPPortraitAppear = swizzle_inst("IUNowPlayingPortraitViewController", "viewWillAppear:", (IMP)hook_np_portrait_appear);
            }
            gOrigNPAlbumLoad         = swizzle_inst("NowPlayingAlbumFrontViewController", "loadView", (IMP)hook_np_album_load);
            gOrigNPAlbumAppear       = swizzle_inst("NowPlayingAlbumFrontViewController", "viewWillAppear:", (IMP)hook_np_album_appear);
            if (!gOrigNPAlbumLoad) {
                gOrigNPAlbumLoad   = swizzle_inst("IUNowPlayingAlbumFrontViewController", "loadView", (IMP)hook_np_album_load);
                gOrigNPAlbumAppear = swizzle_inst("IUNowPlayingAlbumFrontViewController", "viewWillAppear:", (IMP)hook_np_album_appear);
            }
            gOrigCoverFlowInit       = swizzle_inst("MusicCoverFlowView", "initWithFrame:delegate:", (IMP)hook_coverflow_init);
            gOrigCoverFlowPt         = swizzle_inst("MusicCoverFlowView", "_coverFlowPointForTouch:", (IMP)hook_coverflow_pt);
        }
    }

    if (bid && strcmp(bid, "com.apple.springboard") == 0) {
        gOrigSBKbdLayout       = swizzle_inst("SBKeyboard", "layoutSubviews", (IMP)hook_sbkbd_layout);
        gOrigSBKbdSetFrame     = swizzle_inst("SBKeyboard", "setFrame:", (IMP)hook_sbkbd_setframe);
        gOrigSBKbdSetCenter    = swizzle_inst("SBKeyboard", "setCenter:", (IMP)hook_sbkbd_setcenter);
        gOrigSBKbdSetTransform = swizzle_inst("SBKeyboard", "setTransform:", (IMP)hook_sbkbd_settransform);
        (void)swizzle_cls("SBIconListView", "iconColumnsForInterfaceOrientation:", (IMP)hook_sb_cols_3);
        (void)swizzle_cls("SBIconListView", "iconRowsForInterfaceOrientation:", (IMP)hook_sb_rows_3);
        (void)swizzle_cls("SBDockIconListView", "iconColumnsForInterfaceOrientation:", (IMP)hook_sb_cols_3);
        (void)swizzle_cls("SBFolderIconListView", "iconColumnsForInterfaceOrientation:", (IMP)hook_sb_cols_3);
        (void)swizzle_cls("SBAppSwitcherBarView", "iconsPerPage:", (IMP)hook_switcher_icons_per_page);
        (void)swizzle_inst("SBAppSwitcherBarView", "_iconCountForWidth:", (IMP)hook_switcher_count_for_width);
        gOrigSBNowPlayingLayout = swizzle_inst("SBNowPlayingBarView", "_layoutForiPhone", (IMP)hook_sb_nowplaying_layout);
        gOrigSBMediaCtrlLayout  = swizzle_inst("SBNowPlayingBarMediaControlsView", "_layoutForiPhone", (IMP)hook_sb_mediactrl_layout);
        gOrigAwayMediaLayout    = swizzle_inst("SBAwayMediaControlsView", "layoutSubviews", (IMP)hook_away_media_ctrl_layout);
        gOrigSBNowPlayingSheetLayout       = swizzle_inst("SBNowPlayingAlertSheet", "layout", (IMP)hook_sb_nowplaying_sheet_layout);
        /* Do NOT swizzle setTransform:/setCenter: on SBNowPlayingAlertSheet: it inherits
         * them from UIModalView (already swizzled above), so swizzling again double-scales! */
        gOrigSBSetBacklightLevel           = swizzle_inst("SpringBoard", "setBacklightLevel:", (IMP)hook_sb_set_backlight_level);
        gOrigSBListTopInset = swizzle_inst("SBIconListView", "topIconInset", (IMP)hook_sb_list_top_inset);
        gOrigSBListBotInset = swizzle_inst("SBIconListView", "bottomIconInset", (IMP)hook_sb_list_bot_inset);
        gOrigSBDockSetFrame = swizzle_inst("SBDockIconListView", "setFrame:", (IMP)hook_sb_dock_set_frame);
        gOrigSBWallpaperSetAlpha = swizzle_inst("SBWallpaperView", "setAlpha:", (IMP)hook_sb_wallpaper_set_alpha);
        gOrigSBWallpaperChanged  = swizzle_inst("SBWallpaperView", "_wallpaperChanged", (IMP)hook_sb_wallpaper_changed);
        gOrigSBWallpaperResetImg = swizzle_inst("SBWallpaperView", "_resetImage", (IMP)hook_sb_wallpaper_reset_img);
        gOrigSBRootListSetAlpha  = swizzle_inst("SBRootIconListView", "setAlpha:", (IMP)hook_sb_rootlist_set_alpha);
        /* Launch image scaling for apps configured in FIT / FILL / STRETCH modes */
        n31_orig_sbapp_defimg1 = swizzle_inst("SBApplication", "defaultImage:", (IMP)n31_hook_sbapp_defimg1);
        n31_orig_sbapp_defimg2 = swizzle_inst("SBApplication", "defaultImage:snapshotFormat:", (IMP)n31_hook_sbapp_defimg2);
        n31_orig_sb_imgv_setimg = swizzle_inst("UIImageView", "setImage:", (IMP)n31_hook_sb_imgv_setimg);
        n31_orig_sb_imgv_layout = swizzle_inst("UIImageView", "layoutSubviews", (IMP)n31_hook_sb_imgv_layout);
        /* NOTE: Do NOT force CALayer.shouldRasterize on iOS 6 SBIconListView mid-swipe!
         * Baking 256x512 offscreen FBOs during page drags triggers synchronous GPU flushes
         * and full L1 D-cache cleans that cause noticeable Home Screen page-swipe hangs. */
        /* iOS 4/5 SBSearchModel instant local app promotion (uses iOS 4/5 ivar layout;
         * iOS 6+ uses Search.framework SPSearchAgent directly and has different ivar offsets!) */
        if (!objc_getClass("SBWorkspace")) {
            gOrigSBSearchShouldDisplayApps = swizzle_inst("SBSearchModel", "shouldDisplayApplicationSearchResults", (IMP)hook_sb_search_should_display_apps);
            gOrigSBSearchSetQuery = swizzle_inst("SBSearchModel", "setQueryString:", (IMP)hook_sb_search_set_query);
            gOrigSBSearchPromote  = swizzle_inst("SBSearchModel", "_promoteAccumulatedApplicationResults", (IMP)hook_sb_search_promote);
        }
        gOrigSBSearchLayoutCorner = swizzle_inst("SBSearchView", "layoutCornerView", (IMP)hook_sb_search_layout_corner);
        /* iOS 2.x / 3.x SpringBoard (SBIconList / SBButtonBar / SBSearchController) */
        if (objc_getClass("SBIconList") && !objc_getClass("SBIconListView")) {
            (void)swizzle_inst("SBIconList", "maxIconColumns", (IMP)hook_sb3_max_cols);
            (void)swizzle_inst("SBIconList", "maxIconRows", (IMP)hook_sb3_max_rows);
            (void)swizzle_inst("SBIconList", "horizontalIconInset", (IMP)hook_sb3_horiz_inset);
            (void)swizzle_inst("SBIconList", "topIconPadding", (IMP)hook_sb3_top_pad);
            (void)swizzle_inst("SBIconList", "verticalIconPadding", (IMP)hook_sb3_vert_pad);
            gOrigSB3IconListOrigin   = swizzle_inst("SBIconList", "originForIconAtX:Y:", (IMP)hook_sb3_iconlist_origin);
            gOrigSB3IconListDefSize  = swizzle_cls("SBIconList", "defaultSize", (IMP)hook_sb3_iconlist_defsize);
            gOrigSB3ShowKbd          = swizzle_inst("SBSearchView", "setShowsKeyboard:animated:", (IMP)hook_sb3_show_kbd);
            gOrigSB3ButtonBarOrigin  = swizzle_inst("SBButtonBar", "originForIconAtX:Y:", (IMP)hook_sb3_buttonbar_origin);
            gOrigSB3SearchShouldApps = swizzle_inst("SBSearchController", "_shouldDisplayApplicationSearchResults", (IMP)hook_sb3_search_should_apps);
        }
        gOrigSBScreenshotDone = swizzle_inst("SBScreenShotter", "finishedWritingScreenshot:didFinishSavingWithError:context:", (IMP)hook_sb_screenshot_done);
        gOrigCPPoolInit       = swizzle_inst("CPMemoryPool", "initWithLabel:slotLength:", (IMP)hook_cp_pool_init);
        if (objc_getClass("SBLockScreenManager")) {
            if (objc_getClass("SBMainWorkspace")) {
                gOrigSBMainWorkspaceStart = swizzle_cls("SBMainWorkspace", "start", (IMP)hook_ios9_main_workspace_start);
                /* Only gate N31TestCtl on +[SBMainWorkspace start] when that class method actually exists (iOS 10; iOS 9 uses instance init!) */
                if (gOrigSBMainWorkspaceStart) gHasSBMainWorkspace = 1;
            }
            /* Wake/undim screen and dismiss PUIProgressWindow when SpringBoard finishes
             * launching on iOS 8/9/10 (avoids 60s boot-time idle dim blanking on 64 MiB). */
            gOrigIOS9SBDidFinish = swizzle_inst("SpringBoard", "applicationDidFinishLaunching:", (IMP)hook_ios9_sb_did_finish);
            gOrigIOS9SBDidFinishOpts = swizzle_inst("SpringBoard", "application:didFinishLaunchingWithOptions:", (IMP)hook_ios9_sb_did_finish_opts);
            /* Pruned-daemon XPC reconnect & blocking-wait guards for iOS 7/8/9/10 SpringBoard
             * (profiled / IDS / AppLaunchStats / ML3MusicLibrary / imagent are pruned on 64 MiB). */
            gOrigMCPrivXPC = swizzle_inst("MCProfileConnection", "_queueCreateAndResumeXPCConnection", (IMP)hook_ios9_mc_priv_xpc);
            gOrigMCPubXPC  = swizzle_inst("MCProfileConnection", "_queueCreateAndResumePublicXPCConnection", (IMP)hook_ios9_mc_pub_xpc);
            (void)swizzle_inst("SBSetupManager", "updateInSetupMode", (IMP)hook_ios9_setup_mgr_no);
            (void)swizzle_inst("SBSetupManager", "isInSetupMode", (IMP)hook_ios9_setup_mgr_no);
            (void)swizzle_cls("ML3MusicLibrary", "sharedLibrary", (IMP)hook_ios9_ml3_shared_nil);
            (void)swizzle_cls("PLPhotoLibrary", "sharedPhotoLibrary", (IMP)hook_ios9_ml3_shared_nil);
            (void)swizzle_inst("UNSNotificationScheduler", "scheduledLocalNotifications", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("AppLaunchStats", "init", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("IDSService", "initWithService:", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("IDSService", "initWithService:commands:manuallyAckMessages:", (IMP)hook_ios9_uns_nil);
            /* Prevent 30-39s synchronous IMDPersistenceAgent / imagent XPC boot stalls */
            (void)swizzle_inst("IMDaemonController", "blockUntilConnected", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("IMDaemonController", "connectToDaemonWithLaunch:capabilities:blockUntilConnected:", (IMP)hook_ios9_setup_mgr_no);
            (void)swizzle_inst("IMDaemonController", "connectToDaemonWithLaunch:", (IMP)hook_ios9_setup_mgr_no);
            /* Prevent 45s 99% CPU PlugInKit/pkd Today Widget discovery spin on iOS 10 (pkd pruned) */
            (void)swizzle_inst("WGWidgetDiscoveryController", "beginDiscovery", (IMP)hook_ios7_noop_void);
            (void)swizzle_inst("PKHost", "continuouslyDiscoverPlugInsForAttributes:flags:found:", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("PKHost", "discoverPlugInsForAttributes:flags:found:", (IMP)hook_ios7_noop_void);
            (void)swizzle_inst("PKDaemonClient", "initWithServiceName:", (IMP)hook_ios9_uns_nil);
            (void)swizzle_inst("SBLockdownManager", "lockdownState", (IMP)hook_ios7_lockdown_state);
            (void)swizzle_inst("SBLockdownManager", "brickedDevice", (IMP)hook_ios7_bricked_device);
            (void)swizzle_inst("SBLockdownManager", "_setupActivationState", (IMP)hook_ios7_setup_activation_state);
            (void)swizzle_inst("SBTelephonyManager", "init", (IMP)hook_ios7_telephony_init);
            (void)swizzle_cls("SBConferenceManager", "initialize", (IMP)hook_ios7_noop_void);
            (void)swizzle_inst("SBApplicationController", "buildLocationState", (IMP)hook_ios7_noop_void);
            gOrigClockIconImage = swizzle_cls("SBClockApplicationIconImageView", "generateProcessedMappedIconImageWithName:iconOptions:", (IMP)hook_clock_icon_image);
            if (objc_getClass("SBIconLabelLegibilityImage")) {
                gOrigIconLegibImageForLabel = swizzle_cls("SBIconLabelLegibilityImage", "_legibilityImageForIconLabelImage:parameters:", (IMP)hook_icon_legib_image_for_label);
                gOrigSBFImageFromCtx        = swizzle_cls("UIImage", "sbf_imageFromContextWithSize:scale:type:pool:drawing:encapsulation:", (IMP)hook_sbf_image_from_ctx);
            }
            gOrigClockUpdateUnanim = swizzle_inst("SBClockApplicationIconImageView", "_updateUnanimatedWithComponents:", (IMP)hook_clock_update_unanim);
            gOrigClockTimerFired   = swizzle_inst("SBClockApplicationIconImageView", "_timerFiredWithComponents:flags:", (IMP)hook_clock_timer_fired);
            gOrigClockSetAnim      = swizzle_inst("SBClockApplicationIconImageView", "_setAnimating:", (IMP)hook_clock_set_anim);
            (void)swizzle_inst("SBIconListView", "iconRowsForSpacingCalculation", (IMP)hook_ios7_rows_spacing_3);
            (void)swizzle_inst("SBRootIconListView", "iconRowsForSpacingCalculation", (IMP)hook_ios7_rows_spacing_3);
            gOrigIOS7RootTopInset = swizzle_inst("SBRootIconListView", "topIconInset", (IMP)hook_ios7_root_top_inset);
            gOrigIOS7RootBotInset = swizzle_inst("SBRootIconListView", "bottomIconInset", (IMP)hook_ios7_root_bot_inset);
            gOrigIOS7StaticWPInit = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:", (IMP)hook_ios7_static_wp_init);
            gOrigIOS7StaticWPInitTreat = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:treatWallpaper:", (IMP)hook_ios7_static_wp_init_treat);
            gOrigIOS8StaticWPInitVar = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:variant:", (IMP)hook_ios8_static_wp_init_var);
            gOrigIOS8StaticWPInitTreatVar = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:treatWallpaper:variant:", (IMP)hook_ios8_static_wp_init_treat_var);
            gOrigIOS9StaticWPInitVarOpts = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:variant:options:", (IMP)hook_ios9_static_wp_init_var_opts);
            (void)swizzle_inst("SBFStaticWallpaperView", "_displayedSurfaceImage", (IMP)hook_ios9_displayed_surface_img_nil);
            gOrigIOS10StaticWPInitCacheVarOpts = swizzle_inst("SBFStaticWallpaperView", "initWithFrame:wallpaperImage:cacheGroup:variant:options:", (IMP)hook_ios10_static_wp_init_cache_var_opts);
        }
        gOrigAwayLockLayout   = swizzle_inst("SBAwayLockBar", "layoutSubviews", (IMP)hook_away_lock_layout);
        gOrigAwayDateLayout   = swizzle_inst("SBAwayDateView", "layoutSubviews", (IMP)hook_away_date_layout);
        gOrigTPLockLayout     = swizzle_inst("TPBottomLockBar", "layoutSubviews", (IMP)hook_tp_lock_layout);
        gOrigTPLockSetTransform = swizzle_inst("TPBottomLockBar", "setTransform:", (IMP)hook_tp_lock_set_transform);
        gOrigTPLockSetFrame     = swizzle_inst("TPBottomLockBar", "setFrame:", (IMP)hook_tp_lock_set_frame);
        gOrigTPLockDidMoveToWin = swizzle_inst("TPBottomLockBar", "didMoveToWindow", (IMP)hook_tp_lock_did_move_to_win);
        gOrigTPLockAdjustKnob   = swizzle_inst("TPBottomLockBar", "_adjustKnobOrigin", (IMP)hook_tp_lock_adjust_knob);
        gOrigTPKnobSetFrame     = swizzle_inst("TPLockKnobView", "setFrame:", (IMP)hook_tp_knob_set_frame);
        gOrigTPKnobSetCenter    = swizzle_inst("TPLockKnobView", "setCenter:", (IMP)hook_tp_knob_set_center);
        gOrigTPKnobMouseUp      = swizzle_inst("TPLockKnobView", "mouseUp:", (IMP)hook_tp_knob_mouse_up);
        gOrigTPKnobTouchesEnded = swizzle_inst("TPLockKnobView", "touchesEnded:withEvent:", (IMP)hook_tp_knob_touches_ended);
        gOrigSBFDateLayout      = swizzle_inst("SBFLockScreenDateView", "layoutSubviews", (IMP)hook_sbf_date_layout);
        gOrigTPBtnBarLayout   = swizzle_inst("TPBottomButtonBar", "layoutSubviews", (IMP)hook_tp_btnbar_layout);
        gOrigSBPowerDownLayout = swizzle_inst("SBPowerDownView", "layoutSubviews", (IMP)hook_sb_powerdown_layout);
        gOrigActionSliderLayout = swizzle_inst("_UIActionSlider", "layoutSubviews", (IMP)hook_action_slider_layout);
        gOrigCCContentLayout = swizzle_inst("SBControlCenterContentView", "layoutSubviews", (IMP)hook_cc_content_layout);
        gOrigCCUIContainerLayout = swizzle_inst("CCUIControlCenterContainerView", "layoutSubviews", (IMP)hook_ccui_container_layout);
        gOrigTPLCDLayout      = swizzle_inst("TPLCDView", "layoutSubviews", (IMP)hook_tp_lcd_layout);
    }
}

extern long write(int fd, const void *buf, unsigned long count);
extern unsigned long strlen(const char *s);
extern int snprintf(char *str, unsigned long size, const char *fmt, ...);

static void n31_uncaught_exc(id exc) {
    if (!exc) return;
    static char buf[512];
    id name = MSG_ID(exc, sel_registerName("name"));
    id reason = MSG_ID(exc, sel_registerName("reason"));
    const char *ns = name ? MSG_CSTR(name, sel_registerName("UTF8String")) : "?";
    const char *rs = reason ? MSG_CSTR(reason, sel_registerName("UTF8String")) : "?";
    int n = snprintf(buf, sizeof(buf), "N31_EXC: %s | %s\n", ns ? ns : "?", rs ? rs : "?");
    if (n > 0) (void)write(2, buf, (unsigned long)(n < (int)sizeof(buf) ? n : (int)sizeof(buf) - 1));
    char kbuf[256];
    snprintf(kbuf, sizeof(kbuf), "[N31-EXC] bid=%s %s | %.160s",
             gN31TestBid[0] ? gN31TestBid : "?", ns ? ns : "?", rs ? rs : "?");
    n31_klog(kbuf);
    SEL sCallStack = sel_registerName("callStackSymbols");
    id stack = MSG_BOOL1(exc, sel_registerName("respondsToSelector:"), (id)sCallStack)
               ? MSG_ID(exc, sCallStack) : NULL;
    if (stack) {
        id desc = MSG_ID(stack, sel_registerName("description"));
        const char *ds = desc ? MSG_CSTR(desc, sel_registerName("UTF8String")) : NULL;
        if (ds) {
            n = snprintf(buf, sizeof(buf), "N31_STK: %.490s\n", ds);
            if (n > 0) (void)write(2, buf, (unsigned long)(n < (int)sizeof(buf) ? n : (int)sizeof(buf) - 1));
            snprintf(kbuf, sizeof(kbuf), "[N31-STK] %.220s", ds);
            n31_klog(kbuf);
        }
    }
}

/* --------------------------------------------------------------------------
 * 7. CoreBrightness (BrightnessSystem / BrightnessSystemClient) -> AppleARMBacklight
 *
 * Replaces CoreBrightness's NightShift/ALS XPC daemon dependency on iOS 10
 * with a clean direct AppleARMBacklight (hardware backlight) provider so backboardd's
 * gBacklightFactor initializes natively to 1.0f (enabling touch delivery and
 * real hardware backlight control from Settings/Control Center/sleep-wake).
 * -------------------------------------------------------------------------- */
struct n31_objc_super { id receiver; Class super_class; };
struct n31_block_lit {
    void *isa;
    int flags;
    int reserved;
    void (*invoke)(void *, id, id);
};

static float gN31BacklightFactor = 1.0f;
static float gN31BacklightLevel  = 0.625f; /* 0x500 / 0x7ff */
static void *gN31BrBlocks[8];
static id    gN31BrOwners[8];

static void n31_hw_set_backlight(float eff) {
    if (eff < 0.0f) eff = 0.0f;
    if (eff > 1.0f) eff = 1.0f;
    int32_t lvl = (int32_t)(eff * 2047.0f + 0.5f);
    if (lvl < 0) lvl = 0;
    if (lvl > 0x7ff) lvl = 0x7ff;

    static void *(*fn_matching)(const char *) = NULL;
    static uint32_t (*fn_get_svc)(uint32_t, void *) = NULL;
    static int (*fn_set_prop)(uint32_t, void *, void *) = NULL;
    static void (*fn_obj_rel)(uint32_t) = NULL;
    static void *(*fn_cfstr)(void *, const char *, uint32_t) = NULL;
    static void *(*fn_cfnum)(void *, int, const void *) = NULL;
    static void (*fn_cfrel)(void *) = NULL;
    static int resolved = 0;
    if (!resolved) {
        resolved = 1;
        void *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", 1);
        void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", 1);
        if (io) {
            fn_matching = (void *(*)(const char *))dlsym(io, "IOServiceMatching");
            fn_get_svc  = (uint32_t (*)(uint32_t, void *))dlsym(io, "IOServiceGetMatchingService");
            fn_set_prop = (int (*)(uint32_t, void *, void *))dlsym(io, "IORegistryEntrySetCFProperty");
            fn_obj_rel  = (void (*)(uint32_t))dlsym(io, "IOObjectRelease");
        }
        if (cf) {
            fn_cfstr = (void *(*)(void *, const char *, uint32_t))dlsym(cf, "CFStringCreateWithCString");
            fn_cfnum = (void *(*)(void *, int, const void *))dlsym(cf, "CFNumberCreate");
            fn_cfrel = (void (*)(void *))dlsym(cf, "CFRelease");
        }
    }
    if (!fn_matching || !fn_get_svc || !fn_set_prop || !fn_cfstr || !fn_cfnum || !fn_cfrel)
        return;
    void *m = fn_matching("AppleARMBacklight");
    if (!m) return;
    uint32_t svc = fn_get_svc(0, m);
    if (!svc) return;
    void *k = fn_cfstr(NULL, "brightness", 0x08000100u /* kCFStringEncodingUTF8 */);
    void *v = fn_cfnum(NULL, 3 /* kCFNumberSInt32Type */, &lvl);
    if (k && v) (void)fn_set_prop(svc, k, v);
    if (v) fn_cfrel(v);
    if (k) fn_cfrel(k);
    if (fn_obj_rel) fn_obj_rel(svc);
}

static id n31_make_nsnum_float(float f) {
    Class cls = objc_getClass("NSNumber");
    if (!cls) return NULL;
    id o = MSG_ID((id)cls, sel_registerName("alloc"));
    return o ? ((id (*)(id, SEL, float))objc_msgSend)(o, sel_registerName("initWithFloat:"), f) : NULL;
}

static id n31_make_nsnum_int(int v) {
    Class cls = objc_getClass("NSNumber");
    if (!cls) return NULL;
    id o = MSG_ID((id)cls, sel_registerName("alloc"));
    return o ? ((id (*)(id, SEL, int))objc_msgSend)(o, sel_registerName("initWithInt:"), v) : NULL;
}

static id n31_make_nsstr(const char *s) {
    Class cls = objc_getClass("NSString");
    if (!cls) return NULL;
    return ((id (*)(id, SEL, const char *))objc_msgSend)((id)cls, sel_registerName("stringWithUTF8String:"), s);
}

static int n31_extract_float(id val, const char *dict_key, float *out_f) {
    if (!val || !out_f) return 0;
    SEL s_fval = sel_registerName("floatValue");
    if (MSG_BOOL1(val, sel_registerName("respondsToSelector:"), (id)s_fval)) {
        *out_f = MSG_FLT(val, s_fval);
        return 1;
    }
    SEL s_objk = sel_registerName("objectForKey:");
    if (dict_key && MSG_BOOL1(val, sel_registerName("respondsToSelector:"), (id)s_objk)) {
        id k = n31_make_nsstr(dict_key);
        id sub = k ? MSG_ID1(val, s_objk, k) : NULL;
        if (sub && MSG_BOOL1(sub, sel_registerName("respondsToSelector:"), (id)s_fval)) {
            *out_f = MSG_FLT(sub, s_fval);
            return 1;
        }
    }
    return 0;
}

static void n31_fire_br_blocks(id key, id val) {
    if (!key) return;
    for (int i = 0; i < 8; i++) {
        if (gN31BrBlocks[i]) {
            struct n31_block_lit *b = (struct n31_block_lit *)gN31BrBlocks[i];
            if (b->invoke) b->invoke(b, key, val);
        }
    }
}

static id hook_br_init(id self, SEL _cmd) {
    if (!self) return NULL;
    Class cls = object_getClass(self);
    struct n31_objc_super sup = { self, cls ? class_getSuperclass(cls) : NULL };
    typedef id (*SuperFn)(struct n31_objc_super *, SEL);
    SuperFn fn = (SuperFn)dlsym((void *)-2, "objc_msgSendSuper");
    return (fn && sup.super_class) ? fn(&sup, _cmd) : self;
}

static BOOL hook_br_is_als(id self, SEL _cmd) {
    (void)self; (void)_cmd;
    return 0;
}

static id hook_br_copy_prop(id self, SEL _cmd, id key) {
    (void)self; (void)_cmd;
    if (!key) return NULL;
    const char *ks = MSG_CSTR(key, sel_registerName("UTF8String"));
    if (!ks) return NULL;
    if (strcmp(ks, "DisplayBrightnessFactor") == 0 ||
        strcmp(ks, "DisplayBrightnessFactorWithFade") == 0 ||
        strcmp(ks, "DisplayBrightnessFactorPending") == 0) {
        return n31_make_nsnum_float(gN31BacklightFactor);
    }
    if (strcmp(ks, "DisplayBrightness") == 0 ||
        strcmp(ks, "DisplayInitialBrightness") == 0) {
        Class dcls = objc_getClass("NSDictionary");
        id num = n31_make_nsnum_float(gN31BacklightLevel);
        id bk  = n31_make_nsstr("Brightness");
        if (dcls && num && bk) {
            id dict = MSG_ID2((id)dcls, sel_registerName("dictionaryWithObject:forKey:"), num, bk);
            if (dict) MSG_ID(dict, sel_registerName("retain"));
            MSG_VOID(num, sel_registerName("release"));
            return dict;
        }
        return num;
    }
    if (strcmp(ks, "DisplayBackLightArchitecture") == 0 ||
        strcmp(ks, "BacklightCapability") == 0) {
        return n31_make_nsnum_int(1);
    }
    return NULL;
}

static BOOL hook_br_set_prop(id self, SEL _cmd, id val, id key) {
    (void)self; (void)_cmd;
    if (!key) return 1;
    const char *ks = MSG_CSTR(key, sel_registerName("UTF8String"));
    if (!ks) return 1;
    float f = 0.0f;
    if (strcmp(ks, "DisplayBrightnessFactor") == 0 ||
        strcmp(ks, "DisplayBrightnessFactorWithFade") == 0 ||
        strcmp(ks, "DisplayBrightnessFactorPending") == 0) {
        if (n31_extract_float(val, "DisplayBrightnessFactor", &f) ||
            n31_extract_float(val, "BrightnessFactor", &f)) {
            gN31BacklightFactor = f;
            n31_hw_set_backlight(gN31BacklightLevel * gN31BacklightFactor);
            n31_fire_br_blocks(key, val);
        }
    } else if (strcmp(ks, "DisplayBrightness") == 0 ||
               strcmp(ks, "DisplayInitialBrightness") == 0) {
        if (n31_extract_float(val, "Brightness", &f)) {
            gN31BacklightLevel = f;
            n31_hw_set_backlight(gN31BacklightLevel * gN31BacklightFactor);
            n31_fire_br_blocks(key, val);
        }
    }
    return 1;
}

static void hook_br_reg_blk(id self, SEL _cmd, id blk) {
    (void)_cmd;
    void *(*fn_bcopy)(const void *) = (void *(*)(const void *))dlsym((void *)-2, "_Block_copy");
    void (*fn_brel)(const void *)   = (void (*)(const void *))dlsym((void *)-2, "_Block_release");
    void *copied = (blk && fn_bcopy) ? fn_bcopy(blk) : blk;
    int slot = -1;
    for (int i = 0; i < 8; i++) {
        if (gN31BrOwners[i] == self) { slot = i; break; }
        if (slot < 0 && !gN31BrOwners[i]) slot = i;
    }
    if (slot >= 0) {
        if (gN31BrBlocks[slot] && fn_brel) fn_brel(gN31BrBlocks[slot]);
        gN31BrOwners[slot] = copied ? self : NULL;
        gN31BrBlocks[slot] = copied;
    }
}

static void hook_br_reg_blk_props(id self, SEL _cmd, id blk, id props) {
    (void)props;
    hook_br_reg_blk(self, _cmd, blk);
}

static void hook_br_noop(id self, SEL _cmd) {
    (void)self; (void)_cmd;
}

static void install_n31_brightness_hooks(void) {
    static int done = 0;
    if (done) return;
    const char *names[2] = { "BrightnessSystem", "BrightnessSystemClient" };
    int any = 0;
    for (int i = 0; i < 2; i++) {
        if (!objc_getClass(names[i])) continue;
        any = 1;
        (void)swizzle_inst(names[i], "init", (IMP)hook_br_init);
        (void)swizzle_inst(names[i], "isAlsSupported", (IMP)hook_br_is_als);
        (void)swizzle_inst(names[i], "copyPropertyForKey:", (IMP)hook_br_copy_prop);
        (void)swizzle_inst(names[i], "setProperty:forKey:", (IMP)hook_br_set_prop);
        (void)swizzle_inst(names[i], "registerNotificationBlock:", (IMP)hook_br_reg_blk);
        (void)swizzle_inst(names[i], "registerNotificationBlock:forProperties:", (IMP)hook_br_reg_blk_props);
        (void)swizzle_inst(names[i], "unregisterNotificationForKey:", (IMP)hook_br_noop);
        (void)swizzle_inst(names[i], "unregisterNotificationForKeys:", (IMP)hook_br_noop);
    }
    if (any) {
        done = 1;
        n31_console_log("N31UI: CoreBrightness hooks installed\n");
    }
}

static IMP gOrigML3AbsPath = NULL;
static IMP gOrigML3ValForProp = NULL;
static IMP gOrigML3GetValues = NULL;

static id hook_ml3_val_for_prop(id self, SEL _cmd, id prop) {
    id res = gOrigML3ValForProp ? ((id (*)(id, SEL, id))gOrigML3ValForProp)(self, _cmd, prop) : NULL;
    if (prop) {
        const char *ps = MSG_CSTR(prop, sel_registerName("UTF8String"));
        if (ps && strstr(ps, "ML3TrackIntegrityVerify")) {
            if (!res || MSG_INT(res, sel_registerName("intValue")) == 0)
                return nsnum_int(1);
        }
    }
    return res;
}

static void hook_ml3_get_values(id self, SEL _cmd, id *values, const id *props, unsigned count) {
    if (gOrigML3GetValues)
        ((void (*)(id, SEL, id *, const id *, unsigned))gOrigML3GetValues)(self, _cmd, values, props, count);
    if (!values || !props || count > 64) return;
    for (unsigned i = 0; i < count; i++) {
        if (!props[i]) continue;
        const char *ps = MSG_CSTR(props[i], sel_registerName("UTF8String"));
        if (ps && strstr(ps, "ML3TrackIntegrityVerify")) {
            if (!values[i] || MSG_INT(values[i], sel_registerName("intValue")) == 0)
                values[i] = nsnum_int(1);
        }
    }
}

static id hook_ml3_abs_path(id self, SEL _cmd) {
    id res = gOrigML3AbsPath ? ((id (*)(id, SEL))gOrigML3AbsPath)(self, _cmd) : NULL;
    if (res) {
        const char *rs = MSG_CSTR(res, sel_registerName("UTF8String"));
        if (rs && rs[0]) return res;
    }
    id loc = gOrigML3ValForProp
        ? ((id (*)(id, SEL, id))gOrigML3ValForProp)(self, sel_registerName("valueForProperty:"), nsstr("item_extra.location"))
        : MSG_ID1(self, sel_registerName("valueForProperty:"), nsstr("item_extra.location"));
    const char *ls = loc ? MSG_CSTR(loc, sel_registerName("UTF8String")) : NULL;
    if (ls && ls[0]) {
        id base = gOrigML3ValForProp
            ? ((id (*)(id, SEL, id))gOrigML3ValForProp)(self, sel_registerName("valueForProperty:"), nsstr("base_location.path"))
            : MSG_ID1(self, sel_registerName("valueForProperty:"), nsstr("base_location.path"));
        const char *bs = base ? MSG_CSTR(base, sel_registerName("UTF8String")) : NULL;
        if (!bs || !bs[0]) bs = "iTunes_Control/Music";
        char full[512];
        extern int snprintf(char *, unsigned long, const char *, ...);
        snprintf(full, sizeof(full), "/var/mobile/Media/%s/%s", bs, ls);
        return nsstr(full);
    }
    return res;
}

static void install_ml3_path_hooks(void) {
    static int done = 0;
    if (done) return;
    if (!objc_getClass("ML3Track")) return;
    done = 1;
    gOrigML3AbsPath    = swizzle_inst("ML3Track", "absoluteFilePath", (IMP)hook_ml3_abs_path);
    gOrigML3ValForProp = swizzle_inst("ML3Track", "valueForProperty:", (IMP)hook_ml3_val_for_prop);
    if (!gOrigML3ValForProp && objc_getClass("ML3Entity"))
        gOrigML3ValForProp = swizzle_inst("ML3Entity", "valueForProperty:", (IMP)hook_ml3_val_for_prop);
    gOrigML3GetValues  = swizzle_inst("ML3Track", "getValues:forProperties:count:", (IMP)hook_ml3_get_values);
    if (!gOrigML3GetValues && objc_getClass("ML3Entity"))
        gOrigML3GetValues = swizzle_inst("ML3Entity", "getValues:forProperties:count:", (IMP)hook_ml3_get_values);
}

static id hook_app_init(id self, SEL _cmd) {
    static int exc_hooked = 0;
    if (!exc_hooked) {
        exc_hooked = 1;
        void (*fn_set)(void (*)(id)) = (void (*)(void (*)(id)))dlsym((void *)-2, "NSSetUncaughtExceptionHandler");
        if (fn_set) fn_set(n31_uncaught_exc);
    }
    /* Clear legacy SBDontLockEver BEFORE -[SpringBoard init] caches defaults so
     * Power-button locking works cleanly on iOS 1-3 whenever Skip Lock Screen is OFF! */
    if (objc_getClass("SBAwayController")) {
        Class udCls = objc_getClass("NSUserDefaults");
        if (udCls) {
            id ud = MSG_ID((id)udCls, sel_registerName("standardUserDefaults"));
            if (ud) {
                MSG_VOID1(ud, sel_registerName("removeObjectForKey:"), nsstr("SBDontLockEver"));
            }
        }
    }
    install_n31_brightness_hooks();
    install_ml3_path_hooks();
    id res = gOrigAppInit ? ((id (*)(id, SEL))gOrigAppInit)(self, _cmd) : self;
    n31_ui_setup_once();
    install_ml3_path_hooks();
    return res;
}

__attribute__((constructor))
static void n31_ui_tweak_init(void) {
    /* Pure C / ObjC runtime check only — NEVER invoke UIKit/UIScreen before UIApplicationMain! */
    install_n31_brightness_hooks();
    if (!objc_getClass("UIApplication")) return;
    void (*fn_set)(void (*)(id)) = (void (*)(void (*)(id)))dlsym((void *)-2, "NSSetUncaughtExceptionHandler");
    if (fn_set) fn_set(n31_uncaught_exc);
    install_ios7_blur_hooks();
    gOrigAppInit = swizzle_inst("UIApplication", "init", (IMP)hook_app_init);
}
