// gammactl.c — control screen gamma from the command line
// Usage:
//   gammactl inc [step]   // brighter   (default step 0.07)
//   gammactl dec [step]   // darker
//   gammactl set <gamma>  // set exact gamma (e.g. 0.85)
//   gammactl reset        // restore original ramps
//   gammactl get          // print current gamma
//
// Notes: <1.0 brightens, >1.0 darkens. Applies to all active displays.
// Stores originals + current gamma under HKCU\Software\GammaKnob.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")

#define COUNTOF(a) (sizeof(a)/sizeof((a)[0]))

// Registry locations
static const wchar_t *kRegBase       = L"Software\\GammaKnob";
static const wchar_t *kRegDisplays   = L"Software\\GammaKnob\\Displays";
static const wchar_t *kRegGammaMilli = L"GammaMilli"; // REG_DWORD = gamma*1000

// Limits/defaults
static const double kGammaMin = 0.25;
static const double kGammaMax = 3.00;
static const double kDefaultStep = 0.07;
static const double kDefaultGamma = 1.00;

static void clamp_double(double *v, double lo, double hi) {
    if (*v < lo) *v = lo;
    if (*v > hi) *v = hi;
}

static void make_ramp(double gamma, WORD ramp[3][256]) {
    for (int i = 0; i < 256; ++i) {
        double x = (double)i / 255.0;
        double y = pow(x, gamma) * 65535.0;
        if (y < 0) y = 0; if (y > 65535.0) y = 65535.0;
        WORD v = (WORD)(y + 0.5);
        ramp[0][i] = ramp[1][i] = ramp[2][i] = v;
    }
}

static void identity_ramp(WORD ramp[3][256]) {
    for (int i = 0; i < 256; ++i) {
        WORD v = (WORD)(i * 257); // 65535/255 ≈ 257
        ramp[0][i] = ramp[1][i] = ramp[2][i] = v;
    }
}

static bool open_key_rw(HKEY root, const wchar_t *path, HKEY *out) {
    DWORD disp = 0;
    return RegCreateKeyExW(root, path, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, out, &disp) == ERROR_SUCCESS;
}

static bool read_gamma_milli(DWORD *out) {
    HKEY k;
    if (!open_key_rw(HKEY_CURRENT_USER, kRegBase, &k)) return false;
    DWORD type = 0, cb = sizeof(DWORD);
    LONG r = RegQueryValueExW(k, kRegGammaMilli, NULL, &type, (BYTE*)out, &cb);
    RegCloseKey(k);
    return (r == ERROR_SUCCESS && type == REG_DWORD);
}

static void write_gamma_milli(DWORD val) {
    HKEY k;
    if (!open_key_rw(HKEY_CURRENT_USER, kRegBase, &k)) return;
    RegSetValueExW(k, kRegGammaMilli, 0, REG_DWORD, (const BYTE*)&val, sizeof(val));
    RegCloseKey(k);
}

static bool read_original_for_display(const wchar_t *device, WORD ramp[3][256]) {
    HKEY k;
    if (!open_key_rw(HKEY_CURRENT_USER, kRegDisplays, &k)) return false;
    DWORD type = 0, cb = (DWORD)(sizeof(WORD) * 3 * 256);
    LONG r = RegQueryValueExW(k, device, NULL, &type, (BYTE*)ramp, &cb);
    RegCloseKey(k);
    return (r == ERROR_SUCCESS && type == REG_BINARY && cb == sizeof(WORD)*3*256);
}

static void write_original_for_display(const wchar_t *device, const WORD ramp[3][256]) {
    HKEY k;
    if (!open_key_rw(HKEY_CURRENT_USER, kRegDisplays, &k)) return;
    RegSetValueExW(k, device, 0, REG_BINARY, (const BYTE*)ramp, (DWORD)sizeof(WORD)*3*256);
    RegCloseKey(k);
}

typedef struct {
    HDC     hdc;
    wchar_t name[32]; // e.g., L"\\.\DISPLAY1"
} Disp;

static int enumerate_displays(Disp *out, int cap) {
    (void)cap; // unused
    for (DWORD i = 0; ; ++i) {
        DISPLAY_DEVICEW dd;
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesW(NULL, i, &dd, 0)) break;
        if (!(dd.StateFlags & DISPLAY_DEVICE_ACTIVE)) continue;
        if (!(dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)) continue;

        HDC h = CreateDCW(L"DISPLAY", dd.DeviceName, NULL, NULL);
        if (!h) continue;

        out[0].hdc = h;
        wcsncpy_s(out[0].name, COUNTOF(out[0].name), dd.DeviceName, _TRUNCATE);
        return 1; // only the primary
    }
    return 0; // not found
}

static void ensure_originals_saved(Disp *ds, int n) {
    for (int i = 0; i < n; ++i) {
        WORD ramp[3][256];
        if (!read_original_for_display(ds[i].name, ramp)) {
            WORD cur[3][256];
            if (GetDeviceGammaRamp(ds[i].hdc, cur)) {
                write_original_for_display(ds[i].name, cur);
            } else {
                identity_ramp(ramp);
                write_original_for_display(ds[i].name, ramp);
            }
        }
    }
}

static void apply_ramp_all(Disp *ds, int n, const WORD ramp[3][256]) {
    for (int i = 0; i < n; ++i) {
        SetDeviceGammaRamp(ds[i].hdc, (void*)ramp);
    }
}

static int cmd_incdecset(int argc, wchar_t **argv, int mode /*1=inc,-1=dec,2=set*/) {
    Disp ds[16] = {0};
    int n = enumerate_displays(ds, (int)COUNTOF(ds));
    if (n == 0) return 2;

    ensure_originals_saved(ds, n);

    DWORD gm;
    double gamma = read_gamma_milli(&gm) ? (gm / 1000.0) : kDefaultGamma;

    if (mode == 2) {
        if (argc < 3) { fwprintf(stderr, L"set: missing value\n"); goto cleanup; }
        gamma = wcstod(argv[2], NULL);
    } else {
        double step = (argc >= 3) ? wcstod(argv[2], NULL) : kDefaultStep;
        if (step <= 0) step = kDefaultStep;
        if (mode == 1) gamma -= step; // brighter
        else if (mode == -1) gamma += step; // darker
    }

    clamp_double(&gamma, kGammaMin, kGammaMax);

    WORD ramp[3][256];
    make_ramp(gamma, ramp);
    apply_ramp_all(ds, n, ramp);

    DWORD gmilli = (DWORD)(gamma * 1000.0 + 0.5);
    write_gamma_milli(gmilli);
    wprintf(L"gamma=%.3f\n", gamma);

cleanup:
    for (int i = 0; i < n; ++i) DeleteDC(ds[i].hdc);
    return 0;
}

static int cmd_reset(void) {
    Disp ds[16] = {0};
    int n = enumerate_displays(ds, (int)COUNTOF(ds));
    if (n == 0) return 2;

    int restored = 0;
    for (int i = 0; i < n; ++i) {
        WORD orig[3][256];
        if (read_original_for_display(ds[i].name, orig)) {
            SetDeviceGammaRamp(ds[i].hdc, orig);
            restored++;
        } else {
            WORD id[3][256];
            identity_ramp(id);
            SetDeviceGammaRamp(ds[i].hdc, id);
        }
    }
    for (int i = 0; i < n; ++i) DeleteDC(ds[i].hdc);

    write_gamma_milli(1000);
    wprintf(L"reset (%d display%s)\n", restored, restored==1?L"":L"s");
    return 0;
}

static int cmd_get(void) {
    DWORD gm;
    double gamma = read_gamma_milli(&gm) ? (gm / 1000.0) : kDefaultGamma;
    wprintf(L"gamma=%.3f\n", gamma);
    return 0;
}

static void usage(void) {
    wprintf(L"Usage: gammactl inc [step]\n"
            L"       gammactl dec [step]\n"
            L"       gammactl set <gamma>\n"
            L"       gammactl reset\n"
            L"       gammactl get\n");
}

int wmain(int argc, wchar_t **argv) {
    if (argc < 2) { usage(); return 1; }
    if (!_wcsicmp(argv[1], L"inc"))   return cmd_incdecset(argc, argv, 1);
    if (!_wcsicmp(argv[1], L"dec"))   return cmd_incdecset(argc, argv, -1);
    if (!_wcsicmp(argv[1], L"set"))   return cmd_incdecset(argc, argv, 2);
    if (!_wcsicmp(argv[1], L"reset")) return cmd_reset();
    if (!_wcsicmp(argv[1], L"get"))   return cmd_get();
    usage();
    return 1;
}
