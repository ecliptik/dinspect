/* memory.c - base and extended memory detection
 *
 * Extended memory is queried via INT 15h AX=E801h (CX/DX pair, which BIOSes
 * fill in more reliably than AX/BX), falling back to the CMOS RTC's
 * extended-memory registers (0x17/0x18) on pre-E801h BIOSes.
 */

#include <stdio.h>
#include <string.h>
#include <i86.h>
#include "bios.h"
#include "memory.h"
#include "decode.h"

unsigned get_base_memory_kb(void)
{
    unsigned kb;

    _asm {
        int 12h
        mov kb, ax
    }

    return kb;
}

void get_base_memory(char *buf, size_t buflen)
{
    sprintf(buf, "%u KB", get_base_memory_kb());
    buf[buflen - 1] = '\0';
}

/* One reading of extended memory in KB: INT 15h AX=E801h, or CMOS
 * 17h/18h on a BIOS without it.
 */
static unsigned long read_extended_kb(void)
{
    unsigned char err;
    unsigned cx_val, dx_val;

    err = 0;
    cx_val = 0;
    dx_val = 0;

    _asm {
        clc
        mov ax, 0E801h
        int 15h
        jnc ext_have_e801
        mov err, 1
    ext_have_e801:
        mov cx_val, cx
        mov dx_val, dx
    }

    if (err != 0) {
        return (unsigned long)cmos_read(0x17) +
               256UL * (unsigned long)cmos_read(0x18);
    }
    return (unsigned long)cx_val + 64UL * (unsigned long)dx_val;
}

/* Wait for the next BIOS timer tick (about 55 ms). */
static void wait_tick(void)
{
    volatile unsigned __far *ticks = (volatile unsigned __far *)MK_FP(0x40, 0x6C);
    unsigned start = *ticks;

    while (*ticks == start) {
    }
}

#define EXT_TRIES 20

/* The BIOS may work E801 out from CMOS on every call (PhoenixBIOS 4.04
 * does), and a clock chip can go silent for a moment and read all ones.
 * On the Gateway that turned 48128 KB into 65472 KB, once, with nothing
 * to show the number was wrong. So: a reading counts only if the chip
 * answers on both sides of it (the seconds register is never FFh on a
 * working chip), and two readings in a row have to agree.
 */
void get_extended_memory(char *buf, size_t buflen)
{
    unsigned char err;
    unsigned long kb, prev_kb;
    int i, have_prev;

    err = 0;

    _asm {
        mov ah, 88h
        int 15h
        jnc ext_have_88
        mov err, 1
    ext_have_88:
    }

    if (err != 0) {
        /* INT 15h AH=88h itself failed (pre-286 BIOS, typically) -- this
         * means the amount is undetermined, not that it's zero.
         */
        strncpy(buf, "UNKNOWN", buflen - 1);
        buf[buflen - 1] = '\0';
        return;
    }

    have_prev = 0;
    prev_kb = 0;
    for (i = 0; i < EXT_TRIES; i++) {
        int answers = (cmos_read(0x00) != 0xFF);

        kb = read_extended_kb();
        if (cmos_read(0x00) == 0xFF) {
            answers = 0;
        }
        if (answers && have_prev && kb == prev_kb) {
            sprintf(buf, "%lu KB", kb);
            buf[buflen - 1] = '\0';
            return;
        }
        have_prev = answers;
        prev_kb = kb;
        wait_tick();
    }

    strncpy(buf, "UNKNOWN (CMOS not answering)", buflen - 1);
    buf[buflen - 1] = '\0';
}

/* XMS: INT 2Fh AX=4300h reports a driver (AL=80h); AX=4310h gives its
 * far entry point; driver function 00h is the version (BCD), 08h the
 * free total (DX) and largest free block (AX), both in KB. Function 08h
 * is the 16-bit form, so a machine with more than 64 MB free reads at
 * most 65535 KB here -- not a concern on the DOS-era boards this runs
 * on, and the 32-bit 88h form needs a 386 and XMS 3.0 to even ask.
 * The entry point is kept in a static so the inline assembler can call
 * through it DS-relative.
 */
static unsigned long xms_entry;

void get_xms_memory(char *buf, size_t buflen)
{
    unsigned char present;
    unsigned eseg, eoff;
    unsigned ver, largest, total_free;
    unsigned char err;

    present = 0;
    _asm {
        mov ax, 4300h
        int 2Fh
        mov present, al
    }

    if (present != 0x80) {
        format_xms(buf, buflen, 0, 0, 0UL, 0UL);
        return;
    }

    _asm {
        mov ax, 4310h
        int 2Fh
        mov eseg, es
        mov eoff, bx
    }
    xms_entry = ((unsigned long)eseg << 16) | (unsigned long)eoff;

    ver = 0;
    largest = 0;
    total_free = 0;
    err = 0;
    _asm {
        mov ah, 00h
        call dword ptr xms_entry
        mov ver, ax
        mov ah, 08h
        xor bl, bl
        call dword ptr xms_entry
        mov largest, ax
        mov total_free, dx
        mov err, bl
    }

    /* BL=A0h with AX=0 means every block is allocated: 0 KB free is the
     * true answer. Any other error code means the query itself failed.
     */
    if (largest == 0 && err != 0 && err != 0xA0) {
        strncpy(buf, "UNKNOWN (XMS query failed)", buflen - 1);
        buf[buflen - 1] = '\0';
        return;
    }

    format_xms(buf, buflen, 1, ver,
               (unsigned long)total_free, (unsigned long)largest);
}

/* EMS: an expanded-memory manager is a character device whose header
 * sits at the INT 67h vector's segment, with its name at offset 0Ah.
 * "EMMXXXX0" is a manager with pages; "EMMQXXX0" is EMM386 started with
 * NOEMS, which keeps INT 67h (for VCPI) but has no EMS pages -- the
 * vcctrl rig's Gateway runs that way. Only then is INT 67h called:
 * 46h for the version (BCD in AL), 42h for free (BX) and total (DX)
 * 16 KB pages.
 */
#define MEM_MK_FP(vseg, voff) \
    ((char _far *)(((unsigned long)(vseg) << 16) | (unsigned)(voff)))

static int device_name_is(unsigned vseg, const char *name)
{
    char _far *p = MEM_MK_FP(vseg, 0x0A);
    int i;

    for (i = 0; i < 8; i++) {
        if (p[i] != name[i])
            return 0;
    }
    return 1;
}

void get_ems_memory(char *buf, size_t buflen)
{
    unsigned vseg;
    unsigned char st_ver, st_cnt;
    unsigned char ver;
    unsigned free_pages, total_pages;

    vseg = 0;
    _asm {
        mov ax, 3567h
        int 21h
        mov vseg, es
    }

    if (vseg == 0) {
        format_ems(buf, buflen, 0, 0, 0, 0);
        return;
    }
    if (device_name_is(vseg, "EMMQXXX0")) {
        format_ems(buf, buflen, 1, 0, 0, 0);
        return;
    }
    if (!device_name_is(vseg, "EMMXXXX0")) {
        format_ems(buf, buflen, 0, 0, 0, 0);
        return;
    }

    st_ver = 0xFF;
    st_cnt = 0xFF;
    ver = 0;
    free_pages = 0;
    total_pages = 0;
    _asm {
        mov ah, 46h
        int 67h
        mov st_ver, ah
        mov ver, al
        mov ah, 42h
        int 67h
        mov st_cnt, ah
        mov free_pages, bx
        mov total_pages, dx
    }

    if (st_cnt != 0) {
        strncpy(buf, "UNKNOWN (EMS query failed)", buflen - 1);
        buf[buflen - 1] = '\0';
        return;
    }

    format_ems(buf, buflen, 1, st_ver == 0 ? ver : 0,
               free_pages, total_pages);
}
