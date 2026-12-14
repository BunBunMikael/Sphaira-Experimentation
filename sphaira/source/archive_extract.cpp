#include "archive_extract.hpp"
#include "minizip_helper.hpp"
#include "defines.hpp"
#include "log.hpp"

#include <minizip/unzip.h>
#include <cstring>
#include <strings.h>
#include <string_view>

#ifdef ENABLE_RAR
#include <archive.h>
#include <archive_entry.h>
#include <memory>
#endif

namespace sphaira::archive_extract {
namespace {

Result CountLargeZipFiles(ui::ProgressBox* pbox, const fs::FsPath& path, s64& count) {
    zlib_filefunc64_def file_func;
    mz::FileFuncStdio(&file_func);

    auto zfile = unzOpen2_64(path, &file_func);
    R_UNLESS(zfile, Result_UnzOpen2_64);
    ON_SCOPE_EXIT(unzClose(zfile));

    unz_global_info64 ginfo;
    R_UNLESS(UNZ_OK == unzGetGlobalInfo64(zfile, &ginfo), Result_UnzGetGlobalInfo64);

    for (s64 i = 0; i < ginfo.number_entry; i++) {
        R_TRY(pbox->ShouldExitResult());

        if (i > 0) {
            R_UNLESS(UNZ_OK == unzGoToNextFile(zfile), Result_UnzGoToNextFile);
        }

        unz_file_info64 info;
        R_UNLESS(UNZ_OK == unzGetCurrentFileInfo64(zfile, &info, 0, 0, 0, 0, 0, 0), Result_UnzGetCurrentFileInfo64);

        if (info.uncompressed_size > FAT32_MAX_FILE_SIZE) {
            count++;
        }
    }

    R_SUCCEED();
}

#ifdef ENABLE_RAR
using ArchivePtr = std::unique_ptr<struct archive, decltype(&archive_read_free)>;

// split archives (name.part1.rar) are not supported.
bool IsMultiVolume(std::string_view path) {
    if (path.size() < 4) {
        return false;
    }
    path.remove_suffix(4); // .rar

    const auto dot = path.rfind(".part");
    if (dot == path.npos) {
        return false;
    }

    const auto number = path.substr(dot + 5);
    return !number.empty() && number.find_first_not_of("0123456789") == number.npos;
}

// the utf8 name works no matter what the current locale is.
const char* EntryName(struct archive_entry* entry) {
    const auto name = archive_entry_pathname_utf8(entry);
    return name ? name : archive_entry_pathname(entry);
}

bool IsSafeName(const char* name) {
    return name && name[0] != '\0' && name[0] != '/' && thread::IsSafeEntryName(name);
}

Result OpenRar(const fs::FsPath& path, ArchivePtr& a) {
    R_UNLESS(!IsMultiVolume(path.s), Result_RarMultiVolume);

    a.reset(archive_read_new());
    R_UNLESS(a, Result_RarOpen);

    archive_read_support_format_rar(a.get());
    archive_read_support_format_rar5(a.get());

    if (ARCHIVE_OK != archive_read_open_filename(a.get(), path, 1024 * 64)) {
        log_write("failed to open rar: %s %s\n", path.s, archive_error_string(a.get()));
        R_THROW(Result_RarOpen);
    }

    R_SUCCEED();
}

// sets entry to nullptr once there are no more entries.
Result NextEntry(struct archive* a, struct archive_entry*& entry) {
    const auto r = archive_read_next_header(a, &entry);
    if (r == ARCHIVE_EOF) {
        entry = nullptr;
        R_SUCCEED();
    }

    // checked first as encrypted headers are reported as a read error.
    R_UNLESS(archive_read_has_encrypted_entries(a) <= 0, Result_RarEncrypted);

    if (r != ARCHIVE_OK && r != ARCHIVE_WARN) {
        log_write("failed to read rar header: %s\n", archive_error_string(a));
        R_THROW(Result_RarReadHeader);
    }

    R_SUCCEED();
}

Result CountLargeRarFiles(ui::ProgressBox* pbox, const fs::FsPath& path, s64& count) {
    ArchivePtr a{nullptr, archive_read_free};
    R_TRY(OpenRar(path, a));

    for (;;) {
        R_TRY(pbox->ShouldExitResult());

        struct archive_entry* entry;
        R_TRY(NextEntry(a.get(), entry));
        if (!entry) {
            break;
        }

        // fail here, before anything has been written.
        R_UNLESS(IsSafeName(EntryName(entry)), Result_RarBadPath);

        if (archive_entry_size(entry) > FAT32_MAX_FILE_SIZE) {
            count++;
        }
    }

    R_SUCCEED();
}

Result TransferUnrar(ui::ProgressBox* pbox, struct archive* a, fs::Fs* fs, const fs::FsPath& path, s64 size, thread::Mode mode) {
    Result rc;
    if (R_FAILED(rc = fs->CreateDirectoryRecursivelyWithPath(path)) && rc != FsError_PathAlreadyExists) {
        log_write("failed to create folder: %s 0x%04X\n", path.s, rc);
        R_THROW(rc);
    }

    if (R_FAILED(rc = fs->CreateFile(path, size, 0)) && rc != FsError_PathAlreadyExists) {
        log_write("failed to create file: %s 0x%04X\n", path.s, rc);
        R_THROW(rc);
    }

    // don't leave a broken file behind. declared before the file so that it
    // runs after the file has been closed.
    bool success = false;
    ON_SCOPE_EXIT(if (!success) { fs->DeleteFile(path); });

    fs::File f;
    R_TRY(fs->OpenFile(path, FsOpenMode_Write, &f));

    // only update the size if this is an existing file.
    if (rc == FsError_PathAlreadyExists) {
        R_TRY(f.SetSize(size));
    }

    if (size) {
        R_TRY(thread::Transfer(pbox, size,
            [&](void* data, s64 off, s64 size, u64* bytes_read) -> Result {
                const auto result = archive_read_data(a, data, size);
                if (result <= 0) {
                    log_write("failed to read rar: %s %s\n", path.s, archive_error_string(a));
                    R_THROW(Result_RarReadData);
                }

                *bytes_read = result;
                R_SUCCEED();
            },
            [&](const void* data, s64 off, s64 size) -> Result {
                return f.Write(off, data, size, FsWriteOption_None);
            },
            mode
        ));
    }

    // reading past the end is where a bad checksum gets reported.
    u8 end;
    if (archive_read_data(a, &end, sizeof(end)) != 0) {
        log_write("bad rar data: %s %s\n", path.s, archive_error_string(a));
        R_THROW(Result_RarReadData);
    }

    success = true;
    R_SUCCEED();
}
#endif // ENABLE_RAR

} // namespace

Result CountLargeFiles(ui::ProgressBox* pbox, const fs::FsPath& path, s64& count) {
#ifdef ENABLE_RAR
    const std::string_view view{path.s};
    if (view.size() >= 4 && !strcasecmp(view.data() + view.size() - 4, ".rar")) {
        return CountLargeRarFiles(pbox, path, count);
    }
#endif

    return CountLargeZipFiles(pbox, path, count);
}

#ifdef ENABLE_RAR
Result TransferUnrarAll(ui::ProgressBox* pbox, const fs::FsPath& path, fs::Fs* fs, const fs::FsPath& base_path, thread::Mode mode) {
    ArchivePtr a{nullptr, archive_read_free};
    R_TRY(OpenRar(path, a));

    for (;;) {
        R_TRY(pbox->ShouldExitResult());

        struct archive_entry* entry;
        R_TRY(NextEntry(a.get(), entry));
        if (!entry) {
            break;
        }

        const auto type = archive_entry_filetype(entry);
        if (type != AE_IFREG && type != AE_IFDIR) {
            continue;
        }

        const auto name = EntryName(entry);
        R_UNLESS(IsSafeName(name), Result_RarBadPath);
        R_UNLESS(std::strlen(base_path) + std::strlen(name) + 2 <= sizeof(fs::FsPath), Result_RarBadPath);

        const auto out = fs::AppendPath(base_path, name);
        pbox->NewTransfer(name);

        if (type == AE_IFDIR) {
            Result rc;
            if (R_FAILED(rc = fs->CreateDirectoryRecursively(out)) && rc != FsError_PathAlreadyExists) {
                log_write("failed to create folder: %s 0x%04X\n", out.s, rc);
                R_THROW(rc);
            }
        } else {
            R_UNLESS(!archive_entry_is_data_encrypted(entry), Result_RarEncrypted);
            R_TRY(TransferUnrar(pbox, a.get(), fs, out, archive_entry_size(entry), mode));
        }
    }

    R_SUCCEED();
}
#endif // ENABLE_RAR

} // namespace sphaira::archive_extract
