/* test_decode.c - host-side tests for src/decode.c (no DOS, no hardware).
 * Built and run by `make test` with the host's C compiler.
 */

#include <stdio.h>
#include <string.h>
#include "../src/decode.h"

static int failures = 0;

static void expect_str(const char *what, const char *got, const char *want)
{
    if (strcmp(got, want) != 0) {
        printf("FAIL %s: got \"%s\", want \"%s\"\n", what, got, want);
        failures++;
    }
}

static void expect_ul(const char *what, unsigned long got, unsigned long want)
{
    if (got != want) {
        printf("FAIL %s: got %lu, want %lu\n", what, got, want);
        failures++;
    }
}

int main(void)
{
    char buf[80];
    char tiny[6];

    /* DSP: the minor byte is two decimal digits (Creative numbering). */
    format_dsp_version(buf, sizeof buf, 2, 1);
    expect_str("SB 2.0 DSP", buf, "DSP v2.01");      /* was "DSP v2.1" */
    format_dsp_version(buf, sizeof buf, 4, 5);
    expect_str("SB16 DSP", buf, "DSP v4.05");
    format_dsp_version(buf, sizeof buf, 3, 2);
    expect_str("SB Pro 2 DSP", buf, "DSP v3.02");
    format_dsp_version(buf, sizeof buf, 4, 13);
    expect_str("two-digit minor", buf, "DSP v4.13");
    format_dsp_version(tiny, sizeof tiny, 2, 1);
    expect_str("truncates, never overflows", tiny, "DSP v");

    /* Video chipset: the Gateway's Mach64 CT, now named, with its bus. */
    format_pci_video_chipset(buf, sizeof buf, 0x1002, 0x4354);
    expect_str("ATI 4354", buf, "ATI Mach64 CT (264CT) (PCI)");
    format_pci_video_chipset(buf, sizeof buf, 0x5333, 0x8811);
    expect_str("S3 Trio64", buf, "S3 Trio64 (PCI)");
    format_pci_video_chipset(buf, sizeof buf, 0x1002, 0x5159);
    expect_str("known vendor, unknown chip", buf, "ATI (device 5159, PCI)");
    format_pci_video_chipset(buf, sizeof buf, 0x1234, 0x1111);
    expect_str("unknown vendor", buf, "PCI 1234:1111");

    /* L1 by model: Intel 486 family only. */
    expect_ul("Intel 486DX2", l1_cache_kb_by_model("GenuineIntel", 4, 3), 8);
    expect_ul("Intel 486DX", l1_cache_kb_by_model("GenuineIntel", 4, 1), 8);
    expect_ul("Intel 486SX", l1_cache_kb_by_model("GenuineIntel", 4, 2), 8);
    expect_ul("Intel 486DX4", l1_cache_kb_by_model("GenuineIntel", 4, 8), 16);
    expect_ul("Intel 486DX4 WB", l1_cache_kb_by_model("GenuineIntel", 4, 9), 16);
    expect_ul("Intel unknown 486 model", l1_cache_kb_by_model("GenuineIntel", 4, 6), 0);
    expect_ul("Pentium OverDrive P24T", l1_cache_kb_by_model("GenuineIntel", 5, 3), 32);
    expect_ul("Pentium P54C", l1_cache_kb_by_model("GenuineIntel", 5, 2), 16);
    expect_ul("Pentium P5", l1_cache_kb_by_model("GenuineIntel", 5, 1), 16);
    expect_ul("Pentium MMX", l1_cache_kb_by_model("GenuineIntel", 5, 4), 32);
    expect_ul("Pentium OverDrive for DX4 left alone", l1_cache_kb_by_model("GenuineIntel", 5, 5), 0);
    expect_ul("Pentium Pro left to leaf 2", l1_cache_kb_by_model("GenuineIntel", 6, 1), 0);
    expect_ul("AMD left alone", l1_cache_kb_by_model("AuthenticAMD", 4, 3), 0);
    expect_ul("NULL vendor", l1_cache_kb_by_model(NULL, 4, 3), 0);

    /* XMS: the Gateway's HIMEM (3.00, ~43.5 MB free). */
    format_xms(buf, sizeof buf, 1, 0x0300, 43556UL, 43556UL);
    expect_str("XMS", buf, "43556 KB free, largest 43556 KB (XMS v3.00)");
    format_xms(buf, sizeof buf, 1, 0x0200, 0UL, 0UL);
    expect_str("XMS all allocated", buf, "0 KB free, largest 0 KB (XMS v2.00)");
    format_xms(buf, sizeof buf, 0, 0, 0UL, 0UL);
    expect_str("no XMS", buf, "none");

    /* EMS. */
    format_ems(buf, sizeof buf, 1, 0x40, 512, 1024);
    expect_str("EMS 4.0", buf, "8192 KB free of 16384 KB (EMS v4.0)");
    format_ems(buf, sizeof buf, 1, 0, 0, 0);
    expect_str("EMM386 NOEMS", buf, "none (driver has no EMS pages)");
    format_ems(buf, sizeof buf, 0, 0, 0, 0);
    expect_str("no EMS", buf, "none");

    if (failures == 0)
        printf("test_decode: all passed\n");
    return failures == 0 ? 0 : 1;
}
