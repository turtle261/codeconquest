/*
 * tinyvm.h - a RISC-V Linux computer, stepped at 60 Hz, on TinyEMU 2019-12-21.
 *
 * In exactly one .c file, before any other include:
 *     #define TINYVM_IMPLEMENTATION
 *     #include "tinyvm.h"
 * Compile that file with:  -std=gnu11 -I<path to tinyemu-2019-12-21>
 * Do not compile any TinyEMU .c file yourself. The needed ones are included
 * here, unmodified. Everywhere else, include this header normally.
 *
 * Two channels:
 *   console       person <-> computer   raw terminal bytes, with ANSI escapes
 *   shared files  game   <-> computer   a flat, in-memory 9P directory
 * The guest mounts the directory with:
 *   mount -t 9p -o trans=virtio,version=9p2000.L game /mnt
 *
 * Guest code only runs inside tvm_step(), so calls between steps never race
 * with it. Use each VM from one thread at a time. Guest disk writes stay in
 * memory and are lost on destroy; the image file is never modified.
 * TODO: (re)write.
 */
#if defined(TINYVM_IMPLEMENTATION) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#ifndef TINYVM_H
#define TINYVM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TVM_FILES 64       /* files in the shared directory */
#define TVM_FILE_MAX 65536 /* bytes per shared file */
#define TVM_NAME_MAX 64    /* file name length, including the terminator */

#ifndef TVM_COLS
#define TVM_COLS 80 /* terminal size reported to the guest */
#define TVM_ROWS 25
#endif

typedef struct tvm tvm;

/* image_path is the root filesystem. bbl64.bin and kernel-riscv64.bin must be
 * in the same directory. Returns NULL on failure. */
tvm *tvm_create(const char *image_path, uint32_t ram_mb);
void tvm_destroy(tvm *vm); /* NULL is allowed */

/* Runs 1/60 s of guest time. Returns false once the guest has powered off. */
bool tvm_step(tvm *vm);

/* Keyboard input. Returns the number of bytes accepted. */
size_t tvm_console_write(tvm *vm, const void *data, size_t len);
/* Terminal output. Returns the number of bytes copied. */
size_t tvm_console_read(tvm *vm, void *data, size_t cap);

/* Creates or replaces a shared file. */
bool tvm_file_write(tvm *vm, const char *name, const void *data, size_t len);
/* Returns the file's size, or -1 if it is missing, larger than cap, or the
 * guest still has it open for writing. */
long tvm_file_read(tvm *vm, const char *name, void *data, size_t cap);
bool tvm_file_remove(tvm *vm, const char *name);

#endif /* TINYVM_H */

#if defined(TINYVM_IMPLEMENTATION) && !defined(TINYVM_IMPLEMENTED)
#define TINYVM_IMPLEMENTED

#define CONFIG_RISCV_MAX_XLEN 64
#define MAX_XLEN 64

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cutils.c"
#include "iomem.c"
#include "pci.c"
#include "riscv_cpu.c"
#include "softfp.c"
#include "virtio.c"
const RISCVCPUClass riscv_cpu_class32 = {
    0}; /* 32-bit core: not built, never selected */

/* TinyEMU calls exit() if it cannot allocate RAM, so hand it buffers that
 * tvm_create() has already allocated successfully. */
static _Thread_local uint8_t *tvm__ram, *tvm__low;

static PhysMemoryRange *tvm__register_ram(PhysMemoryMap *map, uint64_t addr,
                                          uint64_t size, int flags) {
  PhysMemoryRange *range = register_ram_entry(map, addr, size, flags);
  range->phys_mem = addr ? tvm__ram : tvm__low;
  return range;
}

static PhysMemoryMap *tvm__mem_map_init(void) {
  PhysMemoryMap *map = phys_mem_map_init();
  map->register_ram = tvm__register_ram;
  return map;
}

#define phys_mem_map_init tvm__mem_map_init
#include "riscv_machine.c"
#undef phys_mem_map_init

/* Symbols TinyEMU expects from the files that are left out. */
SimpleFBState *simplefb_init(PhysMemoryMap *map, uint64_t addr, FBDevice *fb,
                             int w, int h) {
  return NULL; /* no display */
}

void vm_error(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}

#define TVM_HZ 160000000u /* 16 x the guest's 10 MHz timer */
#define TVM_SLICE 100000  /* most cycles run between timer checks */
#define TVM_RING 65536u   /* console buffer size, a power of two */

typedef struct {
  uint8_t data[TVM_RING];
  uint32_t head, tail; /* free-running; tail - head = bytes queued */
} tvm__ring;

typedef struct { /* a shared file */
  char name[TVM_NAME_MAX];
  uint64_t id; /* 9P identity, never reused; 0 is the directory */
  uint32_t size;
  int refs, writers; /* guest handles; writers > 0 means unfinished */
  bool linked;       /* false once removed; freed when refs drops to 0 */
  uint8_t data[TVM_FILE_MAX];
} tvm__file;

struct FSFile {    /* one guest handle (9P fid) */
  tvm__file *file; /* NULL for the directory */
  uint8_t *snap;   /* contents as of the last read at offset 0 */
  uint32_t snap_len;
  bool writing;
};

struct tvm {
  FSDevice fs; /* must be first: FSDevice* is cast to tvm* */
  RISCVMachine *machine;
  VIRTIODevice *blk;
  VIRTIO9PDevice *p9;
  CharacterDevice console;
  BlockDevice disk_dev;
  uint8_t *disk;
  uint64_t sectors, last_id;
  tvm__file *files[TVM_FILES];
  tvm__ring in, out;
  int64_t budget; /* guest cycles still owed; negative after overshoot */
  uint32_t hz_remainder;
  bool halted, sized;
};

/* ---- shared directory ---------------------------------------------------- */

static int tvm__slot(tvm *vm, const char *name) {
  for (int i = 0; i < TVM_FILES; i++)
    if (vm->files[i] && !strcmp(vm->files[i]->name, name))
      return i;
  return -1;
}

static bool tvm__name_ok(const char *name) {
  size_t len = strlen(name);
  return len && len < TVM_NAME_MAX && !strchr(name, '/') && strcmp(name, ".") &&
         strcmp(name, "..");
}

/* Finds or creates a file. Returns 0 or a negative 9P error. */
static int tvm__make(tvm *vm, const char *name, tvm__file **out) {
  int i = tvm__slot(vm, name);
  if (i >= 0) {
    *out = vm->files[i];
    return 0;
  }
  if (!tvm__name_ok(name))
    return -P9_EINVAL;
  for (i = 0; i < TVM_FILES && vm->files[i]; i++) {
  }
  if (i == TVM_FILES)
    return -P9_ENOSPC;
  tvm__file *f = calloc(1, sizeof *f);
  if (!f)
    return -P9_ENOSPC;
  strcpy(f->name, name);
  f->id = ++vm->last_id;
  f->linked = true;
  *out = vm->files[i] = f;
  return 0;
}

static void tvm__release(tvm__file *f) {
  if (!f->linked && !f->refs)
    free(f);
}

static void tvm__unlink(tvm *vm, int slot) {
  tvm__file *f = vm->files[slot];
  vm->files[slot] = NULL;
  f->linked = false;
  tvm__release(f);
}

static void tvm__resize(tvm__file *f, uint32_t size) {
  if (size > f->size)
    memset(f->data + f->size, 0, size - f->size);
  f->size = size;
}

static FSQID tvm__qid(const tvm__file *f) {
  FSQID qid = {f ? P9_QTFILE : P9_QTDIR, 0, f ? f->id : 0};
  return qid;
}

static FSFile *tvm__handle(tvm__file *f) {
  FSFile *h = calloc(1, sizeof *h);
  if (h && f) {
    h->file = f;
    f->refs++;
  }
  return h;
}

static void tvm__opened(FSFile *h, uint32_t flags) {
  if ((flags & P9_O_NOACCESS) != P9_O_RDONLY && !h->writing) {
    h->writing = true;
    h->file->writers++;
  }
  if (flags & P9_O_TRUNC)
    h->file->size = 0;
}

/* The callbacks below are what TinyEMU's 9P server calls for guest requests. */

static void tvm__fs_delete(FSDevice *fs, FSFile *h) {
  if (h->file) {
    h->file->writers -= h->writing;
    h->file->refs--;
    tvm__release(h->file);
  }
  free(h->snap);
  free(h);
}

static int tvm__fs_attach(FSDevice *fs, FSFile **out, FSQID *qid, uint32_t uid,
                          const char *uname, const char *aname) {
  *qid = tvm__qid(NULL);
  *out = tvm__handle(NULL);
  return *out ? 0 : -P9_EIO;
}

static int tvm__fs_walk(FSDevice *fs, FSFile **out, FSQID *qids, FSFile *from,
                        int n, char **names) {
  tvm *vm = (tvm *)fs;
  tvm__file *at = from->file;
  int done = 0;
  for (; done < n && !at; done++) { /* cannot walk into a file */
    if (strcmp(names[done], "..")) {
      int i = tvm__slot(vm, names[done]);
      if (i < 0)
        break;
      at = vm->files[i];
    }
    qids[done] = tvm__qid(at);
  }
  if (n && !done)
    return -P9_ENOENT;
  *out = tvm__handle(at);
  return *out ? done : -P9_EIO;
}

static int tvm__fs_open(FSDevice *fs, FSQID *qid, FSFile *h, uint32_t flags,
                        FSOpenCompletionFunc *cb, void *opaque) {
  if (h->file)
    tvm__opened(h, flags);
  *qid = tvm__qid(h->file);
  return 0;
}

static int tvm__fs_create(FSDevice *fs, FSQID *qid, FSFile *h, const char *name,
                          uint32_t flags, uint32_t mode, uint32_t gid) {
  tvm *vm = (tvm *)fs;
  tvm__file *f;
  if (h->file)
    return -P9_ENOTDIR;
  if ((flags & P9_O_EXCL) && tvm__slot(vm, name) >= 0)
    return -P9_EEXIST;
  int err = tvm__make(vm, name, &f);
  if (err)
    return err;
  h->file = f; /* the directory handle becomes a handle to the open file */
  f->refs++;
  tvm__opened(h, flags);
  *qid = tvm__qid(f);
  return 0;
}

static int tvm__fs_stat(FSDevice *fs, FSFile *h, FSStat *st) {
  memset(st, 0, sizeof *st);
  st->qid = tvm__qid(h->file);
  st->st_mode = h->file ? P9_S_IFREG | 0666 : P9_S_IFDIR | 0777;
  st->st_nlink = h->file ? 1 : 2;
  st->st_size = h->file ? h->file->size : 0;
  st->st_blksize = 4096;
  st->st_blocks = (st->st_size + 511) / 512;
  return 0;
}

static int tvm__fs_setattr(FSDevice *fs, FSFile *h, uint32_t mask,
                           uint32_t mode, uint32_t uid, uint32_t gid,
                           uint64_t size, uint64_t atime, uint64_t atime_ns,
                           uint64_t mtime, uint64_t mtime_ns) {
  if (!(mask & P9_SETATTR_SIZE) || !h->file)
    return 0; /* owners, modes and times are ignored */
  if (size > TVM_FILE_MAX)
    return -P9_ENOSPC;
  tvm__resize(h->file, size);
  return 0;
}

static int tvm__fs_readdir(FSDevice *fs, FSFile *h, uint64_t offset,
                           uint8_t *buf, int count) {
  tvm *vm = (tvm *)fs;
  int pos = 0;
  if (h->file)
    return -P9_ENOTDIR;
  for (uint64_t i = offset; i < TVM_FILES + 2; i++) { /* ".", "..", slots */
    tvm__file *f = i < 2 ? NULL : vm->files[i - 2];
    const char *name = i == 0 ? "." : i == 1 ? ".." : f ? f->name : NULL;
    if (!name)
      continue;
    int len = strlen(name);
    if (pos + 24 + len > count)
      break;
    FSQID qid = tvm__qid(f);
    uint8_t *p = buf + pos; /* qid[13] next[8] type[1] len[2] name */
    p[0] = qid.type;
    put_le32(p + 1, qid.version);
    put_le64(p + 5, qid.path);
    put_le64(p + 13, i + 1);
    p[21] = f ? 8 : 4; /* DT_REG : DT_DIR */
    put_le16(p + 22, len);
    memcpy(p + 24, name, len);
    pos += 24 + len;
  }
  return pos;
}

static int tvm__fs_read(FSDevice *fs, FSFile *h, uint64_t offset, uint8_t *buf,
                        int count) {
  if (!h->file)
    return -P9_EINVAL;
  if (offset == 0) { /* snapshot, so a read split across frames cannot tear */
    uint8_t *snap = realloc(h->snap, h->file->size + 1);
    if (!snap)
      return -P9_EIO;
    h->snap = snap;
    h->snap_len = h->file->size;
    memcpy(snap, h->file->data, h->snap_len);
  }
  if (offset >= h->snap_len)
    return 0;
  if ((uint32_t)count > h->snap_len - offset)
    count = h->snap_len - offset;
  memcpy(buf, h->snap + offset, count);
  return count;
}

static int tvm__fs_write(FSDevice *fs, FSFile *h, uint64_t offset,
                         const uint8_t *buf, int count) {
  if (!h->file)
    return -P9_EINVAL;
  if (offset > TVM_FILE_MAX || (uint32_t)count > TVM_FILE_MAX - offset)
    return -P9_ENOSPC;
  if (offset + count > h->file->size)
    tvm__resize(h->file, offset + count);
  memcpy(h->file->data + offset, buf, count);
  return count;
}

static int tvm__fs_unlinkat(FSDevice *fs, FSFile *dir, const char *name) {
  tvm *vm = (tvm *)fs;
  int i = tvm__slot(vm, name);
  if (i < 0)
    return -P9_ENOENT;
  tvm__unlink(vm, i);
  return 0;
}

static int tvm__fs_renameat(FSDevice *fs, FSFile *dir, const char *name,
                            FSFile *new_dir, const char *new_name) {
  tvm *vm = (tvm *)fs;
  int from = tvm__slot(vm, name), to = tvm__slot(vm, new_name);
  if (from < 0)
    return -P9_ENOENT;
  if (!tvm__name_ok(new_name))
    return -P9_EINVAL;
  if (from == to)
    return 0;
  if (to >= 0)
    tvm__unlink(vm, to);
  strcpy(vm->files[from]->name, new_name);
  return 0;
}

static void tvm__fs_statfs(FSDevice *fs, FSStatFS *st) {
  st->f_bsize = 4096;
  st->f_blocks = st->f_bfree = st->f_bavail = TVM_FILES * TVM_FILE_MAX / 4096;
  st->f_files = st->f_ffree = TVM_FILES;
}

/* Locks always succeed. Subdirectories, links and device nodes are refused. */
static int tvm__fs_lock(FSDevice *fs, FSFile *h, const FSLock *l) {
  return P9_LOCK_SUCCESS;
}
static int tvm__fs_getlock(FSDevice *fs, FSFile *h, FSLock *l) {
  return -P9_ENOTSUP;
}
static int tvm__fs_mkdir(FSDevice *fs, FSQID *q, FSFile *h, const char *n,
                         uint32_t mode, uint32_t gid) {
  return -P9_EPERM;
}
static int tvm__fs_link(FSDevice *fs, FSFile *d, FSFile *h, const char *n) {
  return -P9_EPERM;
}
static int tvm__fs_symlink(FSDevice *fs, FSQID *q, FSFile *h, const char *n,
                           const char *target, uint32_t gid) {
  return -P9_EPERM;
}
static int tvm__fs_mknod(FSDevice *fs, FSQID *q, FSFile *h, const char *n,
                         uint32_t mode, uint32_t major, uint32_t minor,
                         uint32_t gid) {
  return -P9_EPERM;
}
static int tvm__fs_readlink(FSDevice *fs, char *buf, int size, FSFile *h) {
  return -P9_EPERM;
}

bool tvm_file_write(tvm *vm, const char *name, const void *data, size_t len) {
  tvm__file *f;
  if (len > TVM_FILE_MAX || tvm__make(vm, name, &f))
    return false;
  if (len)
    memcpy(f->data, data, len);
  f->size = len;
  return true;
}

long tvm_file_read(tvm *vm, const char *name, void *data, size_t cap) {
  int i = tvm__slot(vm, name);
  if (i < 0)
    return -1;
  tvm__file *f = vm->files[i];
  if (f->writers || f->size > cap)
    return -1;
  memcpy(data, f->data, f->size);
  return f->size;
}

bool tvm_file_remove(tvm *vm, const char *name) {
  int i = tvm__slot(vm, name);
  if (i >= 0)
    tvm__unlink(vm, i);
  return i >= 0;
}

/* ---- console ------------------------------------------------------------- */

static void tvm__console_out(void *opaque, const uint8_t *buf, int len) {
  tvm__ring *r = &((tvm *)opaque)->out;
  for (int i = 0; i < len; i++) {
    r->data[r->tail++ % TVM_RING] = buf[i];
    if (r->tail - r->head > TVM_RING)
      r->head++; /* full: drop the oldest byte */
  }
}

size_t tvm_console_write(tvm *vm, const void *data, size_t len) {
  tvm__ring *r = &vm->in;
  size_t n = 0;
  while (n < len && r->tail - r->head < TVM_RING)
    r->data[r->tail++ % TVM_RING] = ((const uint8_t *)data)[n++];
  return n;
}

size_t tvm_console_read(tvm *vm, void *data, size_t cap) {
  tvm__ring *r = &vm->out;
  size_t n = 0;
  while (n < cap && r->head != r->tail)
    ((uint8_t *)data)[n++] = r->data[r->head++ % TVM_RING];
  return n;
}

/* Moves queued input into the guest, as far as it has buffers for it. */
static void tvm__console_in(tvm *vm) {
  VIRTIODevice *con = vm->machine->common.console_dev;
  tvm__ring *r = &vm->in;
  if (!vm->sized && virtio_console_can_write_data(con)) { /* driver is up */
    virtio_console_resize_event(con, TVM_COLS, TVM_ROWS);
    vm->sized = true;
  }
  while (r->head != r->tail) {
    int room = virtio_console_get_write_len(con);
    if (room <= 0)
      break;
    uint32_t at = r->head % TVM_RING, n = r->tail - r->head;
    if (n > TVM_RING - at)
      n = TVM_RING - at;
    if (n > (uint32_t)room)
      n = room;
    virtio_console_write_data(con, r->data + at, n);
    r->head += n;
  }
}

/* ---- disk (the whole image is held in memory) ---------------------------- */

static int64_t tvm__disk_sectors(BlockDevice *bd) {
  return ((tvm *)bd->opaque)->sectors;
}

static int tvm__disk_read(BlockDevice *bd, uint64_t sector, uint8_t *buf, int n,
                          BlockDeviceCompletionFunc *cb, void *opaque) {
  tvm *vm = bd->opaque;
  if (sector > vm->sectors || (uint64_t)n > vm->sectors - sector) {
    memset(buf, 0, (size_t)n * SECTOR_SIZE); /* TinyEMU copies it anyway */
    return -1;
  }
  memcpy(buf, vm->disk + sector * SECTOR_SIZE, (size_t)n * SECTOR_SIZE);
  return 0;
}

static int tvm__disk_write(BlockDevice *bd, uint64_t sector, const uint8_t *buf,
                           int n, BlockDeviceCompletionFunc *cb, void *opaque) {
  tvm *vm = bd->opaque;
  if (sector > vm->sectors || (uint64_t)n > vm->sectors - sector)
    return -1;
  memcpy(vm->disk + sector * SECTOR_SIZE, buf, (size_t)n * SECTOR_SIZE);
  return 0;
}

/* ---- machine ------------------------------------------------------------- */

/* HTIF is BIOS console and power switch. TinyEMU exit()s on power off, so the
 * device is wrapped to catch that one command. */
static uint32_t tvm__htif_read(void *opaque, uint32_t offset, int size_log2) {
  return htif_read(((tvm *)opaque)->machine, offset, size_log2);
}

static void tvm__htif_write(void *opaque, uint32_t offset, uint32_t val,
                            int size_log2) {
  tvm *vm = opaque;
  if (offset == 4 && val == 0 && (uint32_t)vm->machine->htif_tohost == 1)
    vm->halted = true;
  else
    htif_write(vm->machine, offset, val, size_log2);
}

static uint8_t *tvm__load(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  uint8_t *data = NULL;
  long size;
  if (f && !fseek(f, 0, SEEK_END) && (size = ftell(f)) > 0 &&
      !fseek(f, 0, SEEK_SET) && (data = malloc(size))) {
    if (fread(data, 1, size, f) == (size_t)size) {
      *len = size;
    } else {
      free(data);
      data = NULL;
    }
  }
  if (f)
    fclose(f);
  if (!data)
    fprintf(stderr, "tinyvm: cannot load %s\n", path);
  return data;
}

static uint8_t *tvm__load_beside(const char *image, const char *name,
                                 size_t *len) {
  char path[1024];
  const char *slash = strrchr(image, '/');
  int dir = slash ? (int)(slash - image) + 1 : 0;
  if (snprintf(path, sizeof path, "%.*s%s", dir, image, name) >=
      (int)sizeof path)
    return NULL;
  return tvm__load(path, len);
}

tvm *tvm_create(const char *image_path, uint32_t ram_mb) {
  tvm *vm = calloc(1, sizeof *vm);
  if (!vm)
    return NULL;

  size_t disk_len = 0, bios_len = 0, kernel_len = 0;
  uint64_t ram_size = (uint64_t)ram_mb << 20;
  vm->disk = tvm__load(image_path, &disk_len);
  uint8_t *bios = tvm__load_beside(image_path, "bbl64.bin", &bios_len);
  uint8_t *kernel =
      tvm__load_beside(image_path, "kernel-riscv64.bin", &kernel_len);

  /* TinyEMU would exit or overflow on a bad fit. The kernel is placed on the
   * first 2 MiB boundary after the BIOS. */
  size_t kernel_at = (bios_len + 0x1fffff) & ~(size_t)0x1fffff;
  if (!vm->disk || disk_len % SECTOR_SIZE || !bios || !kernel ||
      ram_mb > 2048 || ram_size < kernel_at + kernel_len)
    goto fail;

  tvm__ram = calloc(1, ram_size);
  tvm__low = calloc(1, LOW_RAM_SIZE);
  if (!tvm__ram || !tvm__low) {
    free(tvm__ram);
    free(tvm__low);
    goto fail;
  }

  vm->sectors = disk_len / SECTOR_SIZE;
  vm->disk_dev = (BlockDevice){
      .get_sector_count = tvm__disk_sectors,
      .read_async = tvm__disk_read,
      .write_async = tvm__disk_write,
      .opaque = vm,
  };
  vm->console = (CharacterDevice){.opaque = vm, .write_data = tvm__console_out};
  vm->fs = (FSDevice){
      .fs_delete = tvm__fs_delete,
      .fs_statfs = tvm__fs_statfs,
      .fs_attach = tvm__fs_attach,
      .fs_walk = tvm__fs_walk,
      .fs_mkdir = tvm__fs_mkdir,
      .fs_open = tvm__fs_open,
      .fs_create = tvm__fs_create,
      .fs_stat = tvm__fs_stat,
      .fs_setattr = tvm__fs_setattr,
      .fs_readdir = tvm__fs_readdir,
      .fs_read = tvm__fs_read,
      .fs_write = tvm__fs_write,
      .fs_link = tvm__fs_link,
      .fs_symlink = tvm__fs_symlink,
      .fs_mknod = tvm__fs_mknod,
      .fs_readlink = tvm__fs_readlink,
      .fs_renameat = tvm__fs_renameat,
      .fs_unlinkat = tvm__fs_unlinkat,
      .fs_lock = tvm__fs_lock,
      .fs_getlock = tvm__fs_getlock,
  };

  VirtMachineParams p = {
      .vmc = &riscv_machine_class,
      .machine_name = "riscv64",
      .ram_size = ram_size,
      .rtc_real_time = FALSE, /* guest time = cycles run, not the host clock */
      .console = &vm->console,
      .cmdline = "console=hvc0 root=/dev/vda rw",
      .drive_count = 1,
      .tab_drive[0].block_dev = &vm->disk_dev,
      .fs_count = 1,
      .tab_fs[0] = {.tag = "game", .fs_dev = &vm->fs},
      .files[VM_FILE_BIOS] = {.buf = bios, .len = bios_len},
      .files[VM_FILE_KERNEL] = {.buf = kernel, .len = kernel_len},
  };
  vm->machine = (RISCVMachine *)riscv_machine_init(&p);
  free(bios); /* copied into guest RAM */
  free(kernel);

  /* Devices are mapped in creation order: console, disk, 9P. */
  PhysMemoryMap *map = vm->machine->mem_map;
  vm->blk = get_phys_mem_range(map, VIRTIO_BASE_ADDR + VIRTIO_SIZE)->opaque;
  vm->p9 = get_phys_mem_range(map, VIRTIO_BASE_ADDR + 2 * VIRTIO_SIZE)->opaque;

  PhysMemoryRange *htif = get_phys_mem_range(map, HTIF_BASE_ADDR);
  htif->opaque = vm;
  htif->read_func = tvm__htif_read;
  htif->write_func = tvm__htif_write;
  return vm;

fail:
  free(bios);
  free(kernel);
  tvm_destroy(vm);
  return NULL;
}

void tvm_destroy(tvm *vm) {
  if (!vm)
    return;
  if (vm->machine) {
    RISCVCPUState *cpu = vm->machine->cpu_state;
    VIRTIODevice *console = vm->machine->common.console_dev;
    while (!list_empty(&vm->p9->fid_list)) /* close the guest's handles */
      fid_delete(vm->p9, list_entry(vm->p9->fid_list.next, FIDDesc, link)->fid);
    riscv_machine_end(&vm->machine->common); /* RAM, memory map, machine */
    free(cpu);                               /* TinyEMU leaks these */
    free(console);
    free(vm->blk);
    free(vm->p9);
  }
  for (int i = 0; i < TVM_FILES; i++)
    free(vm->files[i]);
  free(vm->disk);
  free(vm);
}

bool tvm_step(tvm *vm) {
  RISCVMachine *m = vm->machine;
  RISCVCPUState *cpu = m->cpu_state;

  /* 160 MHz / 60 is not a whole number, so carry the remainder. */
  vm->hz_remainder += TVM_HZ;
  vm->budget += vm->hz_remainder / 60;
  vm->hz_remainder %= 60;

  while (vm->budget > 0 && !vm->halted) {
    tvm__console_in(vm);
    /* Despite the name, this is what raises the timer interrupt. */
    riscv_machine_get_sleep_duration(&m->common, 0);

    if (cpu->power_down_flag) {
      /* Guest is idle (WFI): jump to the next timer event, or to the end
       * of the frame. Without this, guest time would stop. */
      uint64_t skip = vm->budget;
      uint64_t ticks = m->timecmp - cpu->insn_counter / RTC_FREQ_DIV;
      if (!(cpu->mip & MIP_MTIP) && ticks <= skip / RTC_FREQ_DIV)
        skip = m->timecmp * RTC_FREQ_DIV - cpu->insn_counter;
      cpu->insn_counter += skip;
      vm->budget -= skip;
    } else {
      uint64_t before = cpu->insn_counter;
      riscv_machine_interp(&m->common,
                           vm->budget < TVM_SLICE ? vm->budget : TVM_SLICE);
      vm->budget -= cpu->insn_counter - before;
    }
  }
  return !vm->halted;
}

#endif /* TINYVM_IMPLEMENTATION */
