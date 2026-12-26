
bits 16
org 0x8000

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    ; Enable A20 using the fast A20 gate
    in al, 0x92
    or al, 0x02
    and al, 0xFE
    out 0x92, al

    ; Load the Global Descriptor Table
    lgdt [gdt_descriptor]

    ; Enable Protected Mode: set CR0.PE
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    ; Far jump: load the 32-bit code segment
    jmp dword 0x08:protected_mode

gdt_start:
    dq 0

gdt_code:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b
    db 11001111b
    db 0x00

gdt_data:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b
    db 11001111b
    db 0x00

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

bits 32

protected_mode:
    ; Initialize data segments
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Initialize a safe stack
    mov esp, 0x90000
    cld

    ; VGA text memory: address 0xB8000
    mov edi, 0xB8000
    mov esi, message
    mov ah, 0x0A

print_loop:
    lodsb
    test al, al
    jz finished

    mov [edi], ax
    add edi, 2
    jmp print_loop

finished:
    cli
halt:
    hlt
    jmp halt

message:
    db 'NEBULA: 32-bit Protected Mode!', 0

times 512 - ($ - $$) db 0

