#pragma once

#include <QString>

namespace VoidRay {

class SystemProxyManager {
public:
    SystemProxyManager() = default;
    ~SystemProxyManager();

    bool enable(const QString& host, int httpPort, int socksPort);
    void disable();
    bool isActive() const { return m_active; }

private:
    bool m_active = false;
};

} // namespace VoidRay
