#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "installer.h"
#include "sha256.h"
#include "version.h"

// SlothSlot is one HOME Menu patch: /luma/titles/0004003000008F02/code.ips. Luma applies it at
// boot without checking the HOME Menu version, so it is only installed onto the exact HOME Menu
// it was built for. Earlier AutoCart builds were a replacement HID module plus an IR patch in
// /luma/sysmodules; those are removed on install, but only when they match a known build.

#define TEMP_PATH SLOTHSLOT_PATCH_DIR "/.slothslot.tmp"
#define BACKUP_PATH SLOTHSLOT_PATCH_DIR "/.slothslot.old"
#define OLD_MODULE "/luma/sysmodules/0004013000001D02.cxi"
#define OLD_IR_PATCH "/luma/sysmodules/0004013000003302.ips"

// Earlier SlothSlot HOME patches. Add the previous release's code.ips hash here on each release.
static const char* const knownPatches[] = {
    "9426bbc7ca3e0115617459f5b5f6ec55f3f2b84c7b7eb2aed75b60109b4bc288",  // 2026-12-12 prototype with toggle (2472e4c)
    "58feeee773fec5f86174423484cf81780f033a89ef983984fe58ec56bb4a82ad",  // 2026-12-12 prototype (10c5b60)
    "b2d8922829948c6e79739346e84409e7685ab127214a7609f0d183a62d758d9c",  // 2026-12-12 prototype (1146a88)
};
// AutoCart / SlothSlot HID modules built on Rehid (2026-12-11 and 2026-12-12).
static const char* const knownModules[] = {
    "22af0f9f9f6efd5996daf1c9ffe976bd3a9ebad1b7f9b49ddf990af3f8c1df5d",
    "c2f334dfdca8e70c5317e23578e048a5e13525edbd5f5229c9f27502a9d6c1bf",
    "00c5015601c4c896278e86a51af47ae44e11af29bac8e2eec0d75160e837ac21",
    "136ca97284e0ec2e3c6b712bbc78136db2b06b6fc527e58f49e1f9fd6c4f01ed",
};
// The IR patch shipped with them (identical to upstream Rehid's, so only removed with a known module).
static const char* const knownIrPatches[] = {
    "f0ab2cb7579c0733199c2a6b96da2eb399e5fb1f05dd22849ce898b4b6e2a6f2",
};

typedef enum { FILE_MISSING, FILE_SAME, FILE_KNOWN, FILE_OTHER, FILE_FAILED } FileState;

static FS_Path path(const char* name) { return fsMakePath(PATH_ASCII, name); }

static bool listed(const u8 digest[32], const char* const* list, size_t count) {
    char hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    for (size_t i = 0; i < count; i++)
        if (!strcmp(hex, list[i])) return true;
    return false;
}

// Compare a file with the bundled bytes (may be NULL) and with a list of known hashes.
static FileState checkFile(FS_Archive sd, const char* name, const u8* bytes, u32 size,
                           const char* const* known, size_t knownCount) {
    Handle file;
    Result result = FSUSER_OpenFile(&file, sd, path(name), FS_OPEN_READ, 0);
    if (R_FAILED(result)) return R_SUMMARY(result) == RS_NOTFOUND ? FILE_MISSING : FILE_FAILED;
    u64 length = 0;
    FileState state = R_SUCCEEDED(FSFILE_GetSize(file, &length)) ? FILE_SAME : FILE_FAILED;
    bool same = bytes && length == size;
    Sha256 sha;
    sha256Init(&sha);
    static u8 buffer[16384];
    for (u64 offset = 0; state == FILE_SAME && offset < length;) {
        u32 count = length - offset < sizeof(buffer) ? (u32)(length - offset) : sizeof(buffer);
        u32 read = 0;
        if (R_FAILED(FSFILE_Read(file, &read, offset, buffer, count)) || read != count) { state = FILE_FAILED; break; }
        sha256Update(&sha, buffer, count);
        if (same && memcmp(buffer, bytes + offset, count)) same = false;
        offset += count;
    }
    FSFILE_Close(file);
    if (state != FILE_SAME || same) return state;
    u8 digest[32];
    sha256Final(&sha, digest);
    return listed(digest, known, knownCount) ? FILE_KNOWN : FILE_OTHER;
}

unsigned homeMenuVersion(void) {
    if (R_FAILED(amInit())) return 0;
    u64 id = SLOTHSLOT_HOME_TITLE;
    AM_TitleEntry entry;
    unsigned version = R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_NAND, 1, &id, &entry)) ? entry.version : 0;
    amExit();
    return version;
}

static bool loadPatch(u8** bytes, u32* size) {
    FILE* file = fopen("romfs:/code.ips", "rb");
    if (!file) return false;
    long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool loaded = false;
    if (length > 0 && fseek(file, 0, SEEK_SET) == 0) {
        *size = (u32)length;
        *bytes = malloc(*size);
        loaded = *bytes && fread(*bytes, 1, *size, file) == *size;
    }
    fclose(file);
    return loaded;
}

static bool ensureDirectory(FS_Archive sd, const char* name) {
    Handle dir;
    if (R_SUCCEEDED(FSUSER_OpenDirectory(&dir, sd, path(name)))) {
        FSDIR_Close(dir);
        return true;
    }
    return R_SUCCEEDED(FSUSER_CreateDirectory(sd, path(name), 0));
}

#define COUNT(list) (sizeof(list) / sizeof(*(list)))

typedef struct { FileState patch, module, irPatch; } Found;

static Found scan(FS_Archive sd, const u8* bytes, u32 size) {
    Found f;
    f.patch = checkFile(sd, SLOTHSLOT_PATCH_PATH, bytes, size, knownPatches, COUNT(knownPatches));
    f.module = checkFile(sd, OLD_MODULE, NULL, 0, knownModules, COUNT(knownModules));
    f.irPatch = checkFile(sd, OLD_IR_PATCH, NULL, 0, knownIrPatches, COUNT(knownIrPatches));
    return f;
}

static InstallState summarize(Found f) {
    if (f.patch == FILE_FAILED || f.module == FILE_FAILED || f.irPatch == FILE_FAILED) return INSTALL_ERROR;
    if (f.patch == FILE_OTHER) return INSTALL_CONFLICT;
    bool oldModule = f.module == FILE_KNOWN;  // someone else's HID module can stay: no conflict
    if (f.patch == FILE_SAME) return oldModule ? INSTALL_UPGRADE : INSTALL_READY;
    if (f.patch == FILE_KNOWN || oldModule) return INSTALL_UPGRADE;
    return INSTALL_NEEDED;
}

// Old AutoCart pair: the IR patch first (on its own it would turn off ZL/ZR), then the module.
static bool removeOldModule(FS_Archive sd, Found f) {
    if (f.module != FILE_KNOWN) return true;
    if (f.irPatch == FILE_KNOWN && R_FAILED(FSUSER_DeleteFile(sd, path(OLD_IR_PATCH)))) return false;
    return R_SUCCEEDED(FSUSER_DeleteFile(sd, path(OLD_MODULE)));
}

static bool writeTemp(FS_Archive sd, const u8* bytes, u32 size) {
    FSUSER_DeleteFile(sd, path(TEMP_PATH));  // leftover from an interrupted install
    if (R_FAILED(FSUSER_CreateFile(sd, path(TEMP_PATH), 0, size))) return false;
    Handle file;
    if (R_FAILED(FSUSER_OpenFile(&file, sd, path(TEMP_PATH), FS_OPEN_WRITE, 0))) return false;
    u32 wrote = 0;
    Result result = FSFILE_Write(file, &wrote, 0, bytes, size, FS_WRITE_FLUSH);
    Result closed = FSFILE_Close(file);
    return R_SUCCEEDED(result) && R_SUCCEEDED(closed) && wrote == size &&
        checkFile(sd, TEMP_PATH, bytes, size, NULL, 0) == FILE_SAME;
}

static InstallState install(FS_Archive sd, Found f, const u8* bytes, u32 size) {
    if (f.patch != FILE_SAME) {
        if (!ensureDirectory(sd, "/luma") || !ensureDirectory(sd, "/luma/titles") ||
            !ensureDirectory(sd, SLOTHSLOT_PATCH_DIR) || !writeTemp(sd, bytes, size)) {
            FSUSER_DeleteFile(sd, path(TEMP_PATH));
            return INSTALL_ERROR;
        }
        if (f.patch == FILE_KNOWN) {
            FSUSER_DeleteFile(sd, path(BACKUP_PATH));
            if (R_FAILED(FSUSER_RenameFile(sd, path(SLOTHSLOT_PATCH_PATH), sd, path(BACKUP_PATH)))) {
                FSUSER_DeleteFile(sd, path(TEMP_PATH));
                return INSTALL_ERROR;
            }
        }
        if (R_FAILED(FSUSER_RenameFile(sd, path(TEMP_PATH), sd, path(SLOTHSLOT_PATCH_PATH)))) {
            if (f.patch == FILE_KNOWN) FSUSER_RenameFile(sd, path(BACKUP_PATH), sd, path(SLOTHSLOT_PATCH_PATH));
            FSUSER_DeleteFile(sd, path(TEMP_PATH));
            return INSTALL_ERROR;
        }
        FSUSER_DeleteFile(sd, path(BACKUP_PATH));
    }
    return removeOldModule(sd, f) ? INSTALL_READY : INSTALL_ERROR;
}

// Removes only files SlothSlot or AutoCart installed.
static InstallState uninstall(FS_Archive sd, Found f) {
    if ((f.patch == FILE_SAME || f.patch == FILE_KNOWN) && R_FAILED(FSUSER_DeleteFile(sd, path(SLOTHSLOT_PATCH_PATH))))
        return INSTALL_ERROR;
    if (!removeOldModule(sd, f)) return INSTALL_ERROR;
    FSUSER_DeleteDirectory(sd, path(SLOTHSLOT_PATCH_DIR));  // only succeeds when empty
    return INSTALL_NEEDED;
}

typedef enum { CHECK, INSTALL, UNINSTALL } Action;

static InstallState run(Action action) {
    const bool supported = homeMenuVersion() == SLOTHSLOT_HOME_VERSION;
    if (action == INSTALL && !supported) return INSTALL_UNSUPPORTED;
    u8* bytes = NULL;
    u32 size = 0;
    InstallState state = INSTALL_ERROR;
    FS_Archive sd;
    if (loadPatch(&bytes, &size) && R_SUCCEEDED(FSUSER_OpenArchive(&sd, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, NULL)))) {
        Found f = scan(sd, bytes, size);
        state = summarize(f);
        // A system update can replace the HOME Menu under an installed patch. Luma would still
        // apply it, so offer removal instead of install.
        if (!supported && state != INSTALL_ERROR)
            state = (state == INSTALL_READY || state == INSTALL_UPGRADE) ? INSTALL_STALE : INSTALL_UNSUPPORTED;
        if (action == INSTALL && (state == INSTALL_NEEDED || state == INSTALL_UPGRADE)) state = install(sd, f, bytes, size);
        else if (action == UNINSTALL && (state == INSTALL_READY || state == INSTALL_UPGRADE || state == INSTALL_STALE))
            state = uninstall(sd, f);
        FSUSER_CloseArchive(sd);
    }
    free(bytes);
    return state;
}

InstallState checkInstall(void) { return run(CHECK); }
InstallState installSlothSlot(void) { return run(INSTALL); }
InstallState uninstallSlothSlot(void) { return run(UNINSTALL); }
