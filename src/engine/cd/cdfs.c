#include "common.h"
#include "engine/cd/cdfs.h"
#include "engine/cd/read.h"
#include "engine/lib/inflate.h"
#include "engine/lib/node_pool.h"
#include "engine/lib/string.h"
#include "engine/system/log.h"
#include "memory.h"
#include "strings.h"
#include "psyq.h"

/* the largest size: zlib reads and writes until the stream ends */
#define ZSTREAM_SIZE_UNKNOWN 0x7FFFFFFF

/* The two strings below are small data: declared without their sizes first, so
 * that this file addresses them absolutely, as the original does. */

/* what ends a mount point's path */
extern char D_800643A4[];
char D_800643A4[4] = "/";
/* the version of the zlib decompressStream was built with, for inflateInit_ */
extern u8 D_800643A8[];
u8 D_800643A8[8] = ZLIB_VERSION;

/* Sets the reader up, running; also initializes the drive unless noInit. */
s32 initCdfs(s32 noInit) {
    bzero((u8 *)&CDFS, sizeof(Cdfs)); /* bzero takes bytes */
    initVfsPool();
    nodePoolInit(&CDFS.requests, CDFS.requestNodes, sizeof(CdfsRequest),
                  CDFS_REQUEST_MAX);
    CDFS.hook = skipCdfsHook;
    CDFS.find = findFile;
    /* the no-op hook serves as the idle function too, its argument unused */
    CDFS.idle = (void (*)(s32))skipCdfsHook;
    CDFS.flags |= CDFS_READY;
    if (noInit == 0) {
        return DsInit();
    }
    return 0;
}

/* The default hook and idle function: does nothing. */
void skipCdfsHook(void) {
}

const char STR_CDFS_INVALID_VFS_FILE[] = "CDFS: Invalid VFS file.\n";
const char STR_CDFS_VFS_MOUNTED[] = "CDFS: VFS has been mounted on %s\n";

/* Mounts the VFS archive whose table is read into table on path. Returns
 * it, VFS_FULL when all are in use or VFS_TAKEN when path has one. */
Vfs *mountVfs(char *path, VfsEntry *table, VfsInfo *info) {
    /* the pool's nodes are Vfs, which start with their LinkNode */
    Vfs *vfs = (Vfs *)nodePoolAlloc(&CDFS.vfs);
    Vfs *other;

    if (vfs == NULL) {
        return VFS_FULL;
    }
    getFullPath(vfs->mountPoint, path);
    strcat(vfs->mountPoint, D_800643A4);
    copySlashPath(vfs->mountPoint, vfs->mountPoint);
    copyLowerCase(vfs->mountPoint, vfs->mountPoint);
    /* the mounted list links Vfs nodes, LinkNode first */
    for (other = (Vfs *)CDFS.vfs.used.head; other != NULL; other = (Vfs *)other->link.next) {
        if (strcmp(other->mountPoint, vfs->mountPoint) == 0) {
            nodePoolFree(&CDFS.vfs, &vfs->link);
            return VFS_TAKEN;
        }
    }
    vfsLoadTable(vfs, table, info);
    nodePoolPushBack(&CDFS.vfs, &vfs->link);
    LOG_PRINT(STR_CDFS_VFS_MOUNTED, vfs->mountPoint);
    return vfs;
}

/* Reads the head of the VFS archive at path into info; returns the size
 * of the buffer its table needs, or 0 if it is not a VFS archive. */
s32 loadVfsInfo(VfsInfo *info, char *path) {
    VfsHeader header;
    s32 sector;

    CDFS.flags |= CDFS_VFS_PROBE;
    if (loadFileSync(&header, path, 0, sizeof(header)) != 0) {
        if (header.magic == VFS_MAGIC) {
            sector = DsPosToInt(&CDFS.loc);
            info->tableSector = sector + 1;
            info->count = header.count;
            info->dataSector = sector + header.dataSector;
            return header.count * VFS_BYTES_PER_ENTRY;
        }
        LOG_PRINT(STR_CDFS_INVALID_VFS_FILE);
    }
    return 0;
}

/* Sets the allocator of the VFS tables. */
void setVfsAllocator(AllocFunc zalloc, FreeFunc zfree, void *opaque) {
    CDFS.zalloc = zalloc;
    CDFS.zfree = zfree;
    CDFS.opaque = opaque;
}

/* Inflates the zlib stream at src into dst; returns 0, or 1 on an
 * error. */
s32 decompressStream(void *dst, u8 *src) {
    ZStream stream;
    s32 result;
    s32 failed;

    stream.nextOut = dst;
    stream.nextIn = src;
    stream.availIn = ZSTREAM_SIZE_UNKNOWN;
    stream.availOut = ZSTREAM_SIZE_UNKNOWN;
    stream.zalloc = CDFS.zalloc;
    stream.zfree = CDFS.zfree;
    stream.opaque = CDFS.opaque;
    result = inflateInit_(&stream, D_800643A8, sizeof(ZStream));
    failed = result != Z_OK;
    if (!failed) {
        while (result != Z_STREAM_END) {
            result = inflate(&stream, 0);
            failed = result != Z_OK;
            if (result == Z_STREAM_END) {
                break;
            }
            if (failed) {
                inflateEnd(&stream);
                return failed;
            }
        }
        return inflateEnd(&stream) != Z_OK;
    }
    inflateEnd(&stream);
    return failed;
}

/* Reads and inflates the VFS archive's table into table and makes its
 * entries point: a directory at its entries, a file at its sector. */
void vfsLoadTable(Vfs *this, VfsEntry *table, VfsInfo *info) {
    DslLOC loc;
    VfsEntry *entry = table;
    u32 size;
    u8 *packed;
    s32 i;

    this->entries = entry;
    /* the names follow the entries */
    this->names = (char *)(entry + info->count);
    size = (info->dataSector - info->tableSector) << CD_SECTOR_SHIFT;
    packed = CDFS.zalloc(CDFS.opaque, 1, size);
    DsIntToPos(info->tableSector, &loc);
    syncCdfs(0);
    loadSectors(packed, &loc, 0, size);
    syncCdfs(0);
    decompressStream(entry, packed);
    CDFS.zfree(CDFS.opaque, packed);
    i = info->count;
    while (--i != -1) {
        if (entry->flags & VFS_DIRECTORY) {
            /* the offset in bytes of its entries from the table becomes
             * their address */
            entry->at.sector += (u32)table;
        } else {
            entry->at.sector += info->dataSector;
        }
        entry++;
    }
}
