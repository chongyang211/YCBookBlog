#include "SystemMediaAdapter.h"
#include "stub/StubAdapter.h"

namespace mp {

namespace {
SystemMediaAdapter::Factory g_factory;
}

void SystemMediaAdapter::setFactory(const Factory& factory) {
    g_factory = factory;
}

SystemMediaAdapter* SystemMediaAdapter::create(QObject* parent) {
    if (g_factory) {
        if (SystemMediaAdapter* adapter = g_factory(parent)) return adapter;
    }
    return new StubAdapter(parent);
}

} // namespace mp
