#include "DriverSelection.hpp"
#include <DovEngine/DriverProbe.hpp>
#include <windows.h>
#include <setupapi.h>
#include <devguid.h>
#include <set>
#include <memory>
#include <cstdlib>

namespace Dov {
Drivers::Adapter probeVulkanWindow(HWND hwnd);
namespace {
using namespace Drivers;
using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;
std::wstring variable(const wchar_t *key) {
    DWORD size = GetEnvironmentVariableW(key, nullptr, 0);
    if (!size)
        return {};
    std::wstring out(size, 0);
    DWORD length = GetEnvironmentVariableW(key, out.data(), size);
    if (length >= size)
        return {};
    out.resize(length);
    return out;
}
// Pass an independent environment to CreateProcess. A failed trial must
// never leave its manifest in the editor's environment.
std::vector<wchar_t> environment(const Driver &driver) {
    auto raw = GetEnvironmentStringsW();
    if (!raw)
        throw std::runtime_error("Cannot copy process environment");
    std::unique_ptr<wchar_t, decltype(&FreeEnvironmentStringsW)> owner(raw, FreeEnvironmentStringsW);
    std::vector<std::wstring> entries;
    for (auto line = raw; *line; line += wcslen(line) + 1) {
        std::wstring key(line, wcscspn(line, L"="));
        if (_wcsicmp(key.c_str(), L"VK_DRIVER_FILES") && _wcsicmp(key.c_str(), L"VK_ICD_FILENAMES"))
            entries.emplace_back(line);
    }
    if (!driver.path.empty()) {
        auto path = utf8Path(driver.path).wstring();
        entries.push_back(L"VK_DRIVER_FILES=" + path);
        entries.push_back(L"VK_ICD_FILENAMES=" + path); // Older Windows loaders.
    }
    std::sort(entries.begin(), entries.end(),
              [](auto &a, auto &b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    std::vector<wchar_t> block;
    for (auto &line : entries)
        block.insert(block.end(), line.c_str(), line.c_str() + line.size() + 1);
    block.push_back(0);
    return block;
}
Adapter probe(const Driver &driver) {
    wchar_t exe[32768];
    auto length = GetModuleFileNameW(nullptr, exe, std::size(exe));
    if (!length || length >= std::size(exe))
        return {};
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readEnd{}, writeEnd{};
    if (!CreatePipe(&readEnd, &writeEnd, &security, 4096))
        return {};
    Handle input(readEnd, CloseHandle), output(writeEnd, CloseHandle);
    if (!SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0))
        return {};
    std::wstring command = L"\"" + std::wstring(exe) + L"\" --dov-vk-probe " +
                           std::to_wstring(reinterpret_cast<uintptr_t>(writeEnd));
    auto env = environment(driver);
    // The probe gets only its response handle, never editor/project handles.
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<std::max_align_t> storage(size / sizeof(std::max_align_t) + 1);
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size))
        return {};
    PROCESS_INFORMATION process{};
    bool started =
        UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &writeEnd,
                                  sizeof(writeEnd), nullptr, nullptr) &&
        CreateProcessW(exe, command.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
                       env.data(), nullptr, &startup.StartupInfo, &process);
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    if (!started)
        return {};
    Handle child(process.hProcess, CloseHandle), thread(process.hThread, CloseHandle);
    if (WaitForSingleObject(child.get(), 12000) != WAIT_OBJECT_0) {
        TerminateProcess(child.get(), 1);
        WaitForSingleObject(child.get(), 1000);
        log("Vulkan driver probe timed out");
        return {};
    }
    DWORD code = 1, available = 0, count = 0;
    char data[4096];
    if (!GetExitCodeProcess(child.get(), &code) || code ||
        !PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr) || !available ||
        available > sizeof(data) || !ReadFile(readEnd, data, available, &count, nullptr) ||
        count != available)
        return {};
    try {
        return Json::parse(data, data + count).get<Adapter>();
    } catch (...) {
        return {};
    }
}
std::vector<std::wstring> strings(const wchar_t *key, const wchar_t *value) {
    DWORD bytes = 0;
    auto flags = RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_RT_REG_MULTI_SZ;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, value, flags, nullptr, nullptr, &bytes) != ERROR_SUCCESS ||
        !bytes || bytes > 1024 * 1024)
        return {};
    std::vector<wchar_t> data(bytes / sizeof(wchar_t) + 2);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, value, flags, nullptr, data.data(), &bytes) != ERROR_SUCCESS)
        return {};
    std::vector<std::wstring> result;
    for (auto it = data.data(); *it; it += wcslen(it) + 1)
        result.emplace_back(it);
    return result;
}
struct DisplayInventory {
    std::set<std::wstring> keys;
    std::string hardware;
    DisplayInventory() {
        DISPLAY_DEVICEW d{};
        d.cb = sizeof(d);
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &d, 0); ++i) {
            if (d.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)
                continue;
            constexpr wchar_t prefix[] = L"\\Registry\\Machine\\";
            if (_wcsnicmp(d.DeviceKey, prefix, std::size(prefix) - 1))
                continue;
            auto key = d.DeviceKey + std::size(prefix) - 1;
            keys.insert(key);
            hardware += utf8(d.DeviceID) + "|";
        }
        // EnumDisplayDevices may omit a render-only GPU on a hybrid laptop.
        auto setup = LoadLibraryExW(L"setupapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (setup) {
            auto list = reinterpret_cast<decltype(&SetupDiGetClassDevsW)>(
                GetProcAddress(setup, "SetupDiGetClassDevsW"));
            auto next = reinterpret_cast<decltype(&SetupDiEnumDeviceInfo)>(
                GetProcAddress(setup, "SetupDiEnumDeviceInfo"));
            auto property = reinterpret_cast<decltype(&SetupDiGetDeviceRegistryPropertyW)>(
                GetProcAddress(setup, "SetupDiGetDeviceRegistryPropertyW"));
            auto close = reinterpret_cast<decltype(&SetupDiDestroyDeviceInfoList)>(
                GetProcAddress(setup, "SetupDiDestroyDeviceInfoList"));
            if (list && next && property && close) {
                auto devices = list(&GUID_DEVCLASS_DISPLAY, nullptr, nullptr, DIGCF_PRESENT);
                if (devices != INVALID_HANDLE_VALUE) {
                    SP_DEVINFO_DATA info{};
                    info.cbSize = sizeof(info);
                    for (DWORD i = 0; next(devices, i, &info); ++i) {
                        wchar_t value[1024]{};
                        for (DWORD field : {SPDRP_DRIVER, SPDRP_HARDWAREID}) {
                            if (!property(devices, &info, field, nullptr, reinterpret_cast<BYTE *>(value),
                                          sizeof(value) - sizeof(wchar_t), nullptr))
                                continue;
                            if (field == SPDRP_DRIVER)
                                keys.insert(std::wstring(L"SYSTEM\\CurrentControlSet\\Control\\Class\\") +
                                            value);
                            else
                                hardware += utf8(value) + "|";
                        }
                    }
                    close(devices);
                }
            }
            FreeLibrary(setup);
        }
        for (auto &entry : keys) {
            auto key = entry.c_str();
            hardware += utf8(key) + "|";
            for (auto name : {L"DriverVersion", L"InfPath", L"DriverDate"})
                for (auto &v : strings(key, name))
                    hardware += utf8(v) + "|";
        }
    }
    std::vector<Driver> discover() const {
        std::set<fs::path> paths, folders, disabled;
        wchar_t system[MAX_PATH]{};
        auto n = GetSystemDirectoryW(system, MAX_PATH);
        if (!n || n >= MAX_PATH)
            return {};
        auto root = fs::canonical(system);
        auto trusted = [&](const fs::path &path) {
            auto base = root.wstring() + L"\\";
            return !_wcsnicmp(path.c_str(), base.c_str(), base.size());
        };
        auto collect = [&](const fs::path &path, bool folder) {
            if (!path.is_absolute() || path.native().starts_with(L"\\\\") ||
                path.native().find(L';') != std::wstring::npos)
                return;
            std::error_code ec;
            auto real = fs::canonical(path, ec);
            if (ec || !trusted(real))
                return;
            if (folder)
                folders.insert(real.parent_path());
            else
                paths.insert(real);
        };
        // Query active display packages, including render-only hybrid adapters.
        // SetupAPI is a Windows component. Resolve it optionally on older systems.
        using Locate = BOOL(WINAPI *)(PCWSTR, void *, PCWSTR, PWSTR, DWORD, PDWORD);
        auto setup = LoadLibraryExW(L"setupapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto locate = setup
                          ? reinterpret_cast<Locate>(GetProcAddress(setup, "SetupGetInfDriverStoreLocationW"))
                          : nullptr;
        for (auto &key : keys) {
            for (auto &path : strings(key.c_str(), L"VulkanDriverName"))
                collect(path, false);
            for (auto name : {L"UserModeDriverName", L"InstalledDisplayDrivers"})
                for (auto &path : strings(key.c_str(), name))
                    collect(path, true);
            if (locate)
                for (auto &inf : strings(key.c_str(), L"InfPath")) {
                    wchar_t path[32768];
                    auto source = root.parent_path() / L"INF" / inf;
                    if (locate(source.c_str(), nullptr, nullptr, path, std::size(path), nullptr))
                        collect(path, true);
                }
        }
        if (setup)
            FreeLibrary(setup);
        HKEY key{};
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Khronos\\Vulkan\\Drivers", 0,
                          KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {
            for (DWORD i = 0;; ++i) {
                wchar_t name[16384];
                DWORD size = std::size(name), type = 0, flag = 1, bytes = sizeof(flag);
                auto status = RegEnumValueW(key, i, name, &size, nullptr, &type,
                                            reinterpret_cast<BYTE *>(&flag), &bytes);
                if (status == ERROR_NO_MORE_ITEMS)
                    break;
                if (status == ERROR_MORE_DATA)
                    continue;
                if (status != ERROR_SUCCESS)
                    break;
                if (type != REG_DWORD || bytes != sizeof(flag))
                    continue;
                if (!flag)
                    collect(name, false);
                else
                    disabled.insert(name);
            }
            RegCloseKey(key);
        }
        for (auto &folder : folders) {
            std::error_code ec;
            for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
                if (it->path().extension() == L".json")
                    collect(it->path(), false);
        }
        std::vector<Driver> result;
        for (auto &file : paths)
            try {
                if (std::any_of(disabled.begin(), disabled.end(),
                                [&](auto &v) { return !_wcsicmp(v.c_str(), file.c_str()); }))
                    continue;
                auto dll = library(file);
                if (!dll || !trusted(*dll) || _wcsicmp(dll->extension().c_str(), L".dll"))
                    continue;
                auto stamp = [](const fs::path &p) {
                    return std::to_string(fs::last_write_time(p).time_since_epoch().count()) + ":" +
                           std::to_string(fs::file_size(p));
                };
                result.push_back({utf8(file), stamp(file) + "|" + utf8(*dll) + "|" + stamp(*dll)});
            } catch (const std::exception &) {
                continue;
            }
        return result;
    }
};
} // namespace
int driverProbeMain(const char *channel) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    auto pipe = reinterpret_cast<HANDLE>(std::strtoull(channel, nullptr, 10));
    if (GetFileType(pipe) != FILE_TYPE_PIPE)
        return 1;
    auto window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 96, 96, nullptr, nullptr,
                                  GetModuleHandleW(nullptr), nullptr);
    if (!window)
        return 1;
    int status = 1;
    try {
        auto data = Json(probeVulkanWindow(window)).dump();
        DWORD sent{};
        if (data.size() < 4096 && WriteFile(pipe, data.data(), DWORD(data.size()), &sent, nullptr) &&
            sent == data.size())
            status = 0;
    } catch (const std::exception &e) {
        log(e.what());
    }
    DestroyWindow(window);
    return status;
}
void prepareVulkanDriver() {
    auto local = variable(L"LOCALAPPDATA");
    auto file = fs::path(local) / "DovEngine" / "Vulkan-x64.json";
    Cache cache;
    if (!local.empty())
        try {
            if (fs::is_regular_file(file) && fs::file_size(file) < 1024 * 1024)
                cache = Json::parse(read(file)).get<Cache>();
        } catch (...) {
            cache = {};
        }
    DisplayInventory displays;
    auto selected = select(probe, [&] { return displays.discover(); }, displays.hardware, cache);
    if (!selected.gpu.rank) {
        std::error_code ec;
        if (!local.empty())
            fs::remove(file, ec);
        throw std::runtime_error("No Vulkan driver passed the isolated Windows presentation test.");
    }
    auto path = utf8Path(selected.driver.path).wstring();
    for (auto name : {L"VK_DRIVER_FILES", L"VK_ICD_FILENAMES"})
        if (_wputenv_s(name, path.c_str()) != 0 ||
            !SetEnvironmentVariableW(name, path.empty() ? nullptr : path.c_str())) {
            if (variable(name) != path)
                throw std::runtime_error("Cannot select validated Vulkan driver");
        }
    log("Validated Vulkan adapter: " + selected.gpu.name +
        (path.empty() ? " (system loader)" : " (driver manifest)"));
    if (!local.empty())
        try {
            write(file, Json(cache).dump(2));
        } catch (const std::exception &e) {
            log(e.what());
        }
}
} // namespace Dov
