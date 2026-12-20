#pragma once

#include "core/Models.h"

namespace VoidRay {

class SettingsStore {
public:
    AppSettings load() const;
    void save(const AppSettings& settings) const;
    AppSettings resetDefaults() const;
};

} // namespace VoidRay
