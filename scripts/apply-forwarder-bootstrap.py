#!/usr/bin/env python3
"""Apply the Sphaira-first forwarder bootstrap to the pinned upstream source."""
from pathlib import Path
import sys

root = Path(sys.argv[1])

def replace_once(relative_path: str, old: str, new: str) -> None:
    path = root / relative_path
    content = path.read_text()
    count = content.count(old)
    if count != 1:
        raise SystemExit(f"{relative_path}: expected one patch anchor, found {count}: {old[:100]!r}")
    path.write_text(content.replace(old, new, 1))

replace_once(
    "sphaira/source/owo.cpp",
    """struct ForwarderFiles {
    std::string next_nro_path;
    std::string next_argv;
    std::string hbl32_program;
    std::string redirect_path; // set by prepare_core_launch.
};""",
    """struct ForwarderFiles {
    std::string next_nro_path;
    std::string next_argv;
    std::string return_nro_path;
    std::string return_argv;
    std::string hbl32_program;
    std::string redirect_path; // set by prepare_core_launch.
};"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """        return {read("/nextNroPath"), read("/nextArgv"), read(HBL32_PROGRAM_FILE), read("/redirectPath")};""",
    """        return {
            read("/nextNroPath"),
            read("/nextArgv"),
            read("/returnNroPath"),
            read("/returnArgv"),
            read(HBL32_PROGRAM_FILE),
            read("/redirectPath"),
        };"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """    // fix args to include nro path
    if (config.args.empty()) {
        config.args = config.nro_path;
    } else {
        config.args = config.nro_path + ' ' + config.args;
    }""",
    """    // Preserve the payload. The forwarder starts Sphaira first; Sphaira
    // initializes its own application environment and then launches this NRO.
    const auto target_nro_path = config.nro_path;
    const auto target_args = config.args;
    const auto sphaira_nro_path = App::GetExePath().toString();
    const auto sphaira_argv = nro_add_arg_file(sphaira_nro_path);

    // HBL's initial NRO is Sphaira. The target is recorded as the return NRO:
    // HBL uses it as the final default, so exiting the target exits the title.
    if (target_args.empty()) {
        config.args = target_nro_path;
    } else {
        config.args = target_nro_path + ' ' + target_args;
    }"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """    const auto is_32bit = config.program_nca.empty() && forwarder_nro_is_32bit(config.nro_path);""",
    """    const auto is_32bit = config.program_nca.empty() && forwarder_nro_is_32bit(sphaira_nro_path);"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """        // hbl32 opens nextNroPath as it is: the bare path. the quotes stay
        // in nextArgv, where they keep a path with spaces one argument.
        const auto next_nro_path = is_32bit ? unquote_nro_path(config.nro_path) : config.nro_path;
        FileEntries romfs;
        add_file_entry(romfs, "/nextArgv", config.args.data(), config.args.length());
        add_file_entry(romfs, "/nextNroPath", next_nro_path.data(), next_nro_path.length());""",
    """        // HBL loads Sphaira as the bootstrap NRO. The target is stored in
        // returnNroPath/returnArgv so HBL exits the title when that target ends.
        const auto next_nro_path = is_32bit ? unquote_nro_path(sphaira_nro_path) : sphaira_nro_path;
        FileEntries romfs;
        add_file_entry(romfs, "/nextArgv", sphaira_argv.data(), sphaira_argv.length());
        add_file_entry(romfs, "/nextNroPath", next_nro_path.data(), next_nro_path.length());
        add_file_entry(romfs, "/returnArgv", config.args.data(), config.args.length());
        add_file_entry(romfs, "/returnNroPath", target_nro_path.data(), target_nro_path.length());"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """    return files.redirect_path.empty() && forwarder_id(nro_add_arg_file(unquote_nro_path(files.next_nro_path)), files.next_argv) == program_id;""",
    """    return files.redirect_path.empty() && forwarder_id(
        nro_add_arg_file(unquote_nro_path(files.return_nro_path)), files.return_argv
    ) == program_id;"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """    config.nro_path = unquote_nro_path(files.next_nro_path);
    // argv is the path, then the arguments.
    if (const auto path_size = nro_add_arg_file(config.nro_path).size() + 1; files.next_argv.size() > path_size) {
        config.args = files.next_argv.substr(path_size);
    }""",
    """    config.nro_path = unquote_nro_path(files.return_nro_path);
    // returnArgv is the target path followed by its arguments.
    if (const auto path_size = nro_add_arg_file(config.nro_path).size() + 1; files.return_argv.size() > path_size) {
        config.args = files.return_argv.substr(path_size);
    }"""
)

replace_once(
    "sphaira/source/owo.cpp",
    """} // namespace

void offer_forwarder_update(const std::function<void()>& launch) {""",
    """} // namespace

auto launch_forwarder_target() -> bool {
    const auto& files = forwarder_files();
    if (files.return_nro_path.empty() || files.return_argv.empty()) {
        return false;
    }

    const auto target_path = unquote_nro_path(files.return_nro_path);
    const auto target_path_arg = nro_add_arg_file(target_path);
    if (files.return_argv.size() < target_path_arg.size() ||
        files.return_argv.compare(0, target_path_arg.size(), target_path_arg) != 0) {
        log_write("forwarder bootstrap: invalid returnArgv for %s\\n", target_path.c_str());
        return false;
    }

    std::string target_args;
    if (files.return_argv.size() > target_path_arg.size()) {
        if (files.return_argv[target_path_arg.size()] != ' ') {
            log_write("forwarder bootstrap: malformed target arguments for %s\\n", target_path.c_str());
            return false;
        }
        target_args = files.return_argv.substr(target_path_arg.size() + 1);
    }

    const auto current_path = nro_normalise_path(unquote_nro_path(App::GetExePath().s));
    const auto normalized_target = nro_normalise_path(target_path);
    if (!strcasecmp(current_path.c_str(), normalized_target.c_str())) {
        return false; // launching Sphaira itself is just a normal Sphaira start.
    }

    const auto rc = nro_launch(target_path, target_args);
    if (R_FAILED(rc)) {
        log_write("forwarder bootstrap: failed to launch %s (0x%X)\\n", target_path.c_str(), rc);
        return false;
    }

    log_write("forwarder bootstrap: Sphaira initialized; launching %s\\n", target_path.c_str());
    return true;
}

void offer_forwarder_update(const std::function<void()>& launch) {"""
)

replace_once(
    "sphaira/include/owo.hpp",
    """auto core_launch_pending() -> bool;

} // namespace sphaira""",
    """auto core_launch_pending() -> bool;
// Automatically launch a forwarder's target after Sphaira has initialized.
auto launch_forwarder_target() -> bool;

} // namespace sphaira"""
)

replace_once(
    "sphaira/source/main.cpp",
    """    auto app = std::make_unique<sphaira::App>(argv[0]);
    app->Push<sphaira::ui::menu::main::MainMenu>();
    app->Loop();""",
    """    auto app = std::make_unique<sphaira::App>(argv[0]);
    if (!sphaira::launch_forwarder_target()) {
        app->Push<sphaira::ui::menu::main::MainMenu>();
    }
    app->Loop();"""
)

print("Applied Sphaira-first forwarder bootstrap.")
