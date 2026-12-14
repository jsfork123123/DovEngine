#pragma once
namespace Dov {
#ifdef _WIN32
int driverProbeMain(const char *channel);
void prepareVulkanDriver();
#endif
} // namespace Dov
