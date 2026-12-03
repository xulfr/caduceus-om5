/* The flashed base of the card-only loader (research/OM5II-CARD-ONLY-LOADER-2026-12-03.md §4): FastEndCb's hook, the
 * loader and its patch engine (loader.s), and the Sharpness range data the settings schema needs (base.s). Everything
 * else comes from OM5MOD/CADUCEUS.BIN (card.ld, tools/mkcardblock.py). OM-5 Mark II 1.1 (E148 build 1100). */
SECTIONS {
 .bg_site 0x601b1362 : { *(.bg_site) }
 /* Section 2's tail (OMKit's loader room; dev1..dev14's ext2 / WB gate / ext2d): reached at FastEndCb */
 .loader 0x605af4b0 : { *(.ldr_hook) *(.ldr_task) }
 /* The old setting-111 record table (color_profiles.py OLD_REC), freed by the extended copy */
 .engine 0x604ef064 : { *(.ldr_engine) . = ALIGN(2); *(.base_data) }
 .sharp_d1 0x605122cc : { *(.sharp_d1) }
 .sharp_d2 0x605122e0 : { *(.sharp_d2) }
 .sharp_d3 0x605122f4 : { *(.sharp_d3) }
}
ldr_lo = ADDR(.loader);
ldr_hi = ADDR(.loader) + SIZEOF(.loader);
ldr2_lo = ADDR(.engine);
ldr2_hi = ADDR(.engine) + SIZEOF(.engine);
fastend_resume = 0x601b1367; /* FastEndCb after its first two instructions (movm [a2],(sp); add -4,sp) */
acre_task = 0x60051d5c;    /* acre_Task: d0 2, d1 0, a0 name, a1 entry, (4,sp) prio, (8,sp) stack, (12,sp) 0; call ...,[d2,d3,a2,a3],56 */
dly_tsk = 0x60051a2b;      /* sleep d0 ms; call ...,[d2],8 */
ext_tsk = 0x6003167e;      /* end the calling task; call ...,[a2],8 */
loaded_bits = 0xa26e2694;  /* completed initialization (not the submission word at +4) */
fopen = 0x606aa3bd;        /* a0 path, a1 mode -> a0 handle or 0; call ...,[],4 */
fclose = 0x606aa3c6;       /* a0 handle; call ...,[d2,a2,a3],16 */
fread = 0x606aa54e;        /* a0 buffer, d0 item size, d1 count, a1 handle -> d0 items; call ...,[d2,d3,a2,a3],24 */
MS_A = 0x61e43b88;         /* medium status words: 0xf000 = MOUNT OK */
MS_B = 0x61e43b90;
MS_C = 0x61e43b98;
f_lock = 0x6006e645;       /* the firmware lock (OMKit drv_lock): d0 0 -> d0 status; call ...,[d2],8 */
f_unlock = 0x6006e68e;     /* d0 status; call ...,[d2],8 */
f_dcache_inv = 0x608442e6; /* drop d1 bytes at d0 from this CPU's data cache, no write-back; call ...,[d2,d3,a2,a3],28 */
ASSERT(SIZEOF(.bg_site) == 5, "bg_site replaces 5 bytes")
ASSERT(ADDR(.loader) + SIZEOF(.loader) <= 0x605af800, ".loader leaves section 2")
ASSERT(ADDR(.engine) + SIZEOF(.engine) <= 0x604ef520, ".engine leaves the old 111 record table")
