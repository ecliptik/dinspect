/* decode.c - pure decoding/formatting helpers, no hardware access.
 * See decode.h for why these live apart from the probes that use them.
 */

#include <stdio.h>
#include <string.h>
#include "decode.h"

/* Every formatter writes into a local buffer big enough for its longest
 * possible output, then copies at most buflen-1 bytes, so a short caller
 * buffer truncates instead of overflowing (sprintf has no bound in C89,
 * which Open Watcom's 16-bit target is held to here).
 */
#define LOCAL_LEN 128

static void copy_out(char *buf, size_t buflen, const char *s)
{
    if (buflen == 0)
        return;
    strncpy(buf, s, buflen - 1);
    buf[buflen - 1] = '\0';
}

void format_dsp_version(char *buf, size_t buflen,
                        unsigned major, unsigned minor)
{
    char tmp[LOCAL_LEN];

    sprintf(tmp, "DSP v%u.%02u", major & 0xFFu, minor & 0xFFu);
    copy_out(buf, buflen, tmp);
}

typedef struct {
    unsigned vendor_id;
    const char *name;
} pci_vendor_entry_t;

/* PCI vendor IDs are assigned by the PCI SIG and publicly documented --
 * the same category of fact as a CPUID family/model pair (see cpu.c's
 * cpu_model_name()). Limited to vendors that actually shipped DOS-era
 * video hardware.
 */
static const pci_vendor_entry_t pci_vendors[] = {
    { 0x5333, "S3" },
    { 0x1002, "ATI" },
    { 0x102B, "Matrox" },
    { 0x1013, "Cirrus Logic" },
    { 0x1023, "Trident" },
    { 0x100C, "Tseng Labs" },
    { 0x121A, "3dfx" },
    { 0x10DE, "NVIDIA" },
    { 0x105D, "Number Nine" },
};
#define PCI_VENDOR_COUNT (sizeof(pci_vendors) / sizeof(pci_vendors[0]))

typedef struct {
    unsigned vendor_id;
    unsigned device_id;
    const char *chip_name;
} pci_device_entry_t;

/* Specific chip names for the vendor/device ID pairs this project has
 * a documented or real-hardware-confirmed identity for. Anything else
 * falls back to the vendor name alone or the raw hex IDs -- same "don't
 * guess, show the closest true thing" approach as cpu_model_name()'s
 * fallback to raw family/model numbers.
 *
 * ATI Mach64 IDs: 0x4354 (264CT) is the card in the vcctrl rig's
 * Gateway 2000, seen there as "ATI (device 4354)" on 2026-12-16; the
 * others are the same family's documented PCI device IDs.
 */
static const pci_device_entry_t pci_devices[] = {
    { 0x5333, 0x5631, "ViRGE" },
    { 0x5333, 0x8A01, "ViRGE/DX or /GX" },
    { 0x5333, 0x8A10, "ViRGE/GX2" },
    { 0x5333, 0x8904, "ViRGE/MX+" },
    { 0x5333, 0x883D, "ViRGE/MX" },
    { 0x5333, 0x8810, "Trio32" },
    { 0x5333, 0x8811, "Trio64" },
    { 0x1002, 0x4758, "Mach64 GX" },
    { 0x1002, 0x4358, "Mach64 CX" },
    { 0x1002, 0x4354, "Mach64 CT (264CT)" },
    { 0x1002, 0x5654, "Mach64 VT (264VT)" },
    { 0x1002, 0x4754, "Mach64 GT (3D Rage)" },
};
#define PCI_DEVICE_COUNT (sizeof(pci_devices) / sizeof(pci_devices[0]))

const char *pci_video_vendor_name(unsigned vendor_id)
{
    size_t i;

    for (i = 0; i < PCI_VENDOR_COUNT; i++) {
        if (pci_vendors[i].vendor_id == vendor_id)
            return pci_vendors[i].name;
    }
    return NULL;
}

const char *pci_video_device_name(unsigned vendor_id, unsigned device_id)
{
    size_t i;

    for (i = 0; i < PCI_DEVICE_COUNT; i++) {
        if (pci_devices[i].vendor_id == vendor_id &&
            pci_devices[i].device_id == device_id)
            return pci_devices[i].chip_name;
    }
    return NULL;
}

void format_pci_video_chipset(char *buf, size_t buflen,
                              unsigned vendor_id, unsigned device_id)
{
    char tmp[LOCAL_LEN];
    const char *vendor_name = pci_video_vendor_name(vendor_id);
    const char *chip_name = pci_video_device_name(vendor_id, device_id);

    if (chip_name != NULL)
        sprintf(tmp, "%s %s (PCI)",
                vendor_name != NULL ? vendor_name : "", chip_name);
    else if (vendor_name != NULL)
        sprintf(tmp, "%s (device %04X, PCI)", vendor_name, device_id);
    else
        sprintf(tmp, "PCI %04X:%04X", vendor_id, device_id);

    copy_out(buf, buflen, tmp);
}

unsigned long l1_cache_kb_by_model(const char *vendor,
                                   unsigned family, unsigned model)
{
    if (vendor == NULL || strncmp(vendor, "GenuineIntel", 12) != 0)
        return 0UL;
    if (family == 5) {
        /* P5-core parts report max CPUID leaf 1, so they have no cache
         * leaf either. The size is the code + data total, as CPUID leaf
         * 2 would sum it on later parts.
         */
        switch (model) {
            case 1: case 2: case 7: /* Pentium (P5, P54C): 8 + 8 KB */
                return 16UL;
            case 3:                 /* Pentium OverDrive for 486 (P24T):
                                     * 16 + 16 KB */
            case 4: case 8:         /* Pentium MMX: 16 + 16 KB */
                return 32UL;
            default:                /* other OverDrives: not known here */
                return 0UL;
        }
    }
    if (family != 4)
        return 0UL;

    switch (model) {
        case 0: case 1:     /* 486DX */
        case 2:             /* 486SX */
        case 3:             /* 486DX2 */
        case 4:             /* 486SL */
        case 5:             /* 486SX2 */
        case 7:             /* 486DX2 write-back */
            return 8UL;
        case 8:             /* 486DX4 */
        case 9:             /* 486DX4 write-back */
            return 16UL;
        default:
            return 0UL;
    }
}

void format_xms(char *buf, size_t buflen, int installed,
                unsigned version_bcd,
                unsigned long free_kb, unsigned long largest_kb)
{
    char tmp[LOCAL_LEN];

    if (!installed) {
        copy_out(buf, buflen, "none");
        return;
    }

    sprintf(tmp, "%lu KB free, largest %lu KB (XMS v%X.%02X)",
            free_kb, largest_kb,
            (version_bcd >> 8) & 0xFFu, version_bcd & 0xFFu);
    copy_out(buf, buflen, tmp);
}

void format_ems(char *buf, size_t buflen, int present,
                unsigned version_bcd,
                unsigned free_pages, unsigned total_pages)
{
    char tmp[LOCAL_LEN];

    if (!present) {
        copy_out(buf, buflen, "none");
        return;
    }
    if (total_pages == 0) {
        copy_out(buf, buflen, "none (driver has no EMS pages)");
        return;
    }

    sprintf(tmp, "%lu KB free of %lu KB (EMS v%X.%X)",
            (unsigned long)free_pages * 16UL,
            (unsigned long)total_pages * 16UL,
            (version_bcd >> 4) & 0xFu, version_bcd & 0xFu);
    copy_out(buf, buflen, tmp);
}
