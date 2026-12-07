// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/RHI/RHI.hpp>
#include <iostream>
int main() {
    using namespace Hamun::RHI;
    auto backend = CreateBackend(BackendType::Vulkan);
    BackendCreateInfo info{};
    for (int i = 0; i < 2; ++i) {
        if (!backend || !backend->Initialize(info)) {
            std::cerr << "Vulkan initialization failed\n";
            return 1;
        }
        if (!backend->NativeDeviceHandle() || !backend->NativeCommandQueueHandle() ||
            backend->Adapter().name.empty() || backend->SwapChain()) return 2;
        std::cout << BuildCapabilityReport(*backend);
        backend->Shutdown();
        if (backend->NativeDeviceHandle() || backend->NativeCommandQueueHandle()) return 3;
    }
    return 0;
}
