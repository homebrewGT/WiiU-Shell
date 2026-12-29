#include "storage.h"
#include <stddef.h>
#ifdef __WIIU__
#include <coreinit/filesystem_fsa.h>
#else
#include <sys/statvfs.h>
#endif

bool Storage_Query(uint64_t *available, uint64_t *capacity) {
    bool ok = false;
    if (capacity)
        *capacity = 0;
#ifdef __WIIU__
    // WUT's statvfs rejects the SD mount. The runtime already initialized
    // FSA and mounted the card. Give this query its own client.
    FSAClientHandle client = FSAAddClient(NULL);
    if (client > 0) {
        const char *mount = "/vol/external01";
        ok = FSAGetFreeSpaceSize(client, mount, available) == FS_ERROR_OK;
        FSADeviceInfo info = {0};
        if (ok && capacity && FSAGetDeviceInfo(client, mount, &info) == FS_ERROR_OK &&
            info.deviceSectorSize && info.deviceSizeInSectors <= UINT64_MAX / info.deviceSectorSize)
            *capacity = info.deviceSizeInSectors * info.deviceSectorSize;
        FSADelClient(client);
    }
#else
    struct statvfs v = {0};
    if (!statvfs(".", &v)) {
        *available = (uint64_t)v.f_bavail * v.f_frsize;
        if (capacity)
            *capacity = (uint64_t)v.f_blocks * v.f_frsize;
        ok = true;
    }
#endif
    return ok;
}
