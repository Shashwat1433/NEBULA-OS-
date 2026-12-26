
bits 16
org 0x7C00

start:
    cli

    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    mov [boot_drive], dl
    sti

    ; Read sector 2 into memory at 0000:8000
    mov ah, 0x02
    mov al, 1
    mov ch, 0
    mov cl, 2
    mov dh, 0
    mov dl, [boot_drive]
    mov bx, 0x8000

    int 0x13
    jc disk_error

    ; Jump to Stage 2
    jmp 0x0000:0x8000

disk_error:
    mov si, error_message

print_error:
    lodsb
    test al, al
    jz halt

    mov ah, 0x0E
    int 0x10
    jmp print_error

halt:
    cli
    hlt
    jmp halt

boot_drive:
    db 0

error_message:
    db 'NEBULA: Disk read failed!', 0

times 510 - ($ - $$) db 0
dw 0xAA55

