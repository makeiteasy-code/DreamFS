#pragma once
#include <string>
#include "binary_format.hpp"

namespace dreamfs {

class ConfigStore {
public:
    explicit ConfigStore(const std::string& path);

    bool load_or_init();
    bool save() const;

    const ConfigRecord& get() const;
    ConfigRecord& mutable_get();

    // updates one setting by key name; returns false if unknown or invalid
    bool set_by_key(const std::string& key, const std::string& value, std::string& err);

private:
    std::string file_path_;
    ConfigRecord cfg_{};

    void set_defaults();
};

} // namespace dreamfs

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Declares the ConfigStore class, which handles reading and
 *   writing DreamFS's live control-panel settings in config.bin.
 * - explicit ConfigStore(...): Prevents accidental auto-conversions from a
 *   string into a ConfigStore object.
 * - load_or_init(): Tries to read config.bin on boot. If it isn't there yet,
 *   it fills in default values and creates the file.
 * - save(): Writes the current settings back to disk in binary mode.
 * - get() / mutable_get(): Lets other code read settings safely, or edit
 *   them when the worker applies an admin update.
 * - set_by_key(...): Maps text names like SYSTEM_LOCK or RATE_LIMIT_X to the
 *   right fields inside ConfigRecord.
 */