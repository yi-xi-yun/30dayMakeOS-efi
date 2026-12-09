ENTRY(app_main)

SECTIONS
{
    . = 0xffff800000000000;
    
    .text : {
        *(.text*)
    }
    
    . = ALIGN(4096);
    .data : {
        *(.data*)
    }
    
    . = ALIGN(4096);
    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)
    }
}