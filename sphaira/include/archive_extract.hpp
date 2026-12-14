#pragma once

#include "fs.hpp"
#include "ui/progress_box.hpp"
#include "threaded_file_transfer.hpp"
#include <switch.h>

namespace sphaira::archive_extract {

// largest file that FAT32 can hold is one byte short of 4GiB.
constexpr s64 FAT32_MAX_FILE_SIZE = 0xFFFFFFFF;

// adds the number of files inside the archive that are too big for FAT32.
// only reads the headers where the format allows it, nothing is written.
Result CountLargeFiles(ui::ProgressBox* pbox, const fs::FsPath& path, s64& count);

#ifdef ENABLE_RAR
// extracts every file in a .rar (RAR4 and RAR5) into base_path.
Result TransferUnrarAll(ui::ProgressBox* pbox, const fs::FsPath& path, fs::Fs* fs, const fs::FsPath& base_path, thread::Mode mode = thread::Mode::SingleThreadedIfSmaller);
#endif

} // namespace sphaira::archive_extract
