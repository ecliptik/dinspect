/* decode.h - pure decoding/formatting helpers, no hardware access.
 *
 * Everything here turns raw values a probe already read (a DSP version
 * byte pair, a PCI vendor/device ID, a CPUID family/model, XMS/EMS
 * counts) into report text. No inline assembly and no DOS calls, so the
 * same file builds under Open Watcom for the real program and under the
 * host's own C compiler for `make test` (tests/test_decode.c).
 */

#ifndef DOSFETCH_DECODE_H
#define DOSFETCH_DECODE_H

#include <stddef.h>

/* "DSP v<major>.<minor>" with the minor byte as two decimal digits, the
 * way Creative numbers DSP versions: major 2 / minor 1 is DSP 2.01 (an
 * SB 2.0), not "2.1"; 4/5 is 4.05 (an SB16).
 */
void format_dsp_version(char *buf, size_t buflen,
                        unsigned major, unsigned minor);

/* PCI vendor name for a DOS-era video vendor, or NULL if not in the table. */
const char *pci_video_vendor_name(unsigned vendor_id);

/* Chip name for a known vendor/device pair, or NULL if not in the table. */
const char *pci_video_device_name(unsigned vendor_id, unsigned device_id);

/* The "Video Chipset" value for a VGA device found on the PCI bus:
 * "<vendor> <chip> (PCI)", "<vendor> (device XXXX, PCI)" or
 * "PCI XXXX:XXXX". The bus is named because the same chip families
 * also shipped on VLB/ISA, which this probe cannot see at all.
 */
void format_pci_video_chipset(char *buf, size_t buflen,
                              unsigned vendor_id, unsigned device_id);

/* On-chip (L1) cache size in KB implied by a CPUID vendor/family/model
 * for parts that have no cache-descriptor leaf at all (every 486),
 * or 0 if this table does not know the part. Intel only, from Intel's
 * own datasheets: 486DX/SX/DX2/SX2/SL carry 8 KB, the DX4 16 KB; on
 * family 5 (max leaf 1, no cache leaf) the code + data total: 16 KB for
 * the Pentium, 32 KB for the Pentium OverDrive for 486 (P24T) and the
 * Pentium MMX.
 */
unsigned long l1_cache_kb_by_model(const char *vendor,
                                   unsigned family, unsigned model);

/* The "XMS Memory" value. installed == 0 -> "none". Otherwise
 * "<free> KB free, largest <largest> KB (XMS v<major>.<minor 2 digits>)",
 * with the version taken from XMS function 00h's BCD AX.
 */
void format_xms(char *buf, size_t buflen, int installed,
                unsigned version_bcd,
                unsigned long free_kb, unsigned long largest_kb);

/* The "EMS Memory" value. present == 0 -> "none". Otherwise
 * "<free> KB free of <total> KB (EMS v<major>.<minor>)" from INT 67h
 * function 42h page counts (16 KB pages) and function 46h's BCD AL.
 * A driver that answers but has no pages at all (EMM386 NOEMS keeps
 * INT 67h for VCPI) -> "none (driver has no EMS pages)".
 */
void format_ems(char *buf, size_t buflen, int present,
                unsigned version_bcd,
                unsigned free_pages, unsigned total_pages);

#endif
