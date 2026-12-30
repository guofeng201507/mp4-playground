/* Injected code lives in the zero-filled FIRM XIP gap at flash 0x19000..0x39000 (CPU 0xC19000..0xC39000).
 * 0x18A8E..0x39470 is a verified 133,602-byte all-zero run; all RAM load segments come from
 * 0xE030..0x18A92 and 0x39470..0x474A0 and never touch this window. */

MEMORY
{
	CODE (rx) : ORIGIN = 0x00C19000, LENGTH = 0x20000
}

SECTIONS
{
	.text : {
		KEEP(*(.text.entry*))
		*(.text .text.*)
		*(.rodata .rodata.*)
		. = ALIGN(4);
		__fw_menu_start = .;
		KEEP(*(.fw_menu))
		__fw_menu_end = .;
	} > CODE

	.data : { *(.data .data.*) } > CODE
	.bss : { *(.bss .bss.* COMMON) } > CODE

	/DISCARD/ : { *(.ARM.exidx* .ARM.extab* .comment .note*) }
}

ASSERT(SIZEOF(.data) == 0, "writable globals are not supported: .data must be empty")
ASSERT(SIZEOF(.bss) == 0, "writable globals are not supported: .bss must be empty")
