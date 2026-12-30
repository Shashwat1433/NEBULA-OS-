# NEBULA OS Filesystem

## Purpose
The filesystem subsystem provides file storage and access interfaces.

## Components
- **INITRD:** Provides initial files loaded during boot.
- **RAMFS:** Provides in-memory file storage and file operations.
- **VFS:** Provides a common interface for filesystem operations.

## Source Layout
- `INITRD/initrd.c`
- `RAMFS/ramfs.c`
- `VFS/vfs.c`

Shared headers are maintained separately under `include/Filesystem/`.

## Integration
The kernel initializes the filesystem subsystem and uses its interfaces to access files.

## Learning Order
1. Study INITRD and understand boot-time file data.
2. Study RAMFS and its file operations.
3. Study VFS and how it connects filesystem interfaces.
