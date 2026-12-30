// SPDX-License-Identifier: MIT
// DeviceGroupStorage.cpp
#include "stdafx.h"
#include "DeviceGroupStorage.h"
#include "Utils.h"
#include "Logging.h"

namespace
{
    // Every group is a multi-string value, named after its position, holding the group name followed by its device instance paths
    constexpr auto DeviceGroupsKey{ L"Software\\Nefarius Software Solutions e.U.\\HidHide\\DeviceGroups" };

    typedef std::unique_ptr<std::remove_pointer<HKEY>::type, decltype(&::RegCloseKey)> CloseKeyPtr;
}

namespace HidHide
{
    DeviceGroups LoadDeviceGroups()
    {
        TRACE_ALWAYS(L"");
        DeviceGroups result;
        for (size_t index{}; ; index++)
        {
            auto const valueName{ std::to_wstring(index) };
            DWORD size{};
            auto status{ ::RegGetValueW(HKEY_CURRENT_USER, DeviceGroupsKey, valueName.c_str(), RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &size) };
            if (ERROR_FILE_NOT_FOUND == status) break;
            if (ERROR_UNSUPPORTED_TYPE == status) continue;
            if (ERROR_SUCCESS != status) THROW_WIN32(status);

            std::vector<WCHAR> buffer((size / sizeof(WCHAR)) + 1);
            size = static_cast<DWORD>(buffer.size() * sizeof(WCHAR));
            status = ::RegGetValueW(HKEY_CURRENT_USER, DeviceGroupsKey, valueName.c_str(), RRF_RT_REG_MULTI_SZ, nullptr, buffer.data(), &size);
            if (ERROR_SUCCESS != status) THROW_WIN32(status);

            // Skip anything that couldn't have been written by us
            DeviceGroup group;
            for (LPCWSTR it{ buffer.data() }; (UNICODE_NULL != *it); it += (::wcslen(it) + 1))
            {
                if (group.name.empty()) group.name = NormalizeGroupName(it); else group.deviceInstancePaths.emplace(it);
                if (group.name.empty()) break;
            }
            if ((GroupNameIsValid(group.name)) && (!GroupNameIsInUse(result, group.name, result.size()))) result.emplace_back(group);
        }
        return (result);
    }

    _Use_decl_annotations_
    void SaveDeviceGroups(DeviceGroups const& groups)
    {
        TRACE_ALWAYS(L"");
        HKEY handle{};
        if (auto const status{ ::RegCreateKeyExW(HKEY_CURRENT_USER, DeviceGroupsKey, 0, nullptr, REG_OPTION_NON_VOLATILE, (KEY_QUERY_VALUE | KEY_SET_VALUE), nullptr, &handle, nullptr) }; (ERROR_SUCCESS != status)) THROW_WIN32(status);
        CloseKeyPtr const key(handle, &::RegCloseKey);

        for (size_t index{}; (index < groups.size()); index++)
        {
            std::vector<WCHAR> buffer;
            auto const append{ [&buffer](std::wstring const& value) { buffer.insert(std::end(buffer), value.c_str(), value.c_str() + value.size() + 1); } };
            append(groups.at(index).name);
            for (auto const& deviceInstancePath : groups.at(index).deviceInstancePaths) append(deviceInstancePath);
            buffer.emplace_back(UNICODE_NULL);
            if (auto const status{ ::RegSetValueExW(key.get(), std::to_wstring(index).c_str(), 0, REG_MULTI_SZ, reinterpret_cast<BYTE const*>(buffer.data()), static_cast<DWORD>(buffer.size() * sizeof(WCHAR))) }; (ERROR_SUCCESS != status)) THROW_WIN32(status);
        }

        // Remove the values left behind by groups that no longer exist
        for (size_t index{ groups.size() }; ; index++)
        {
            auto const status{ ::RegDeleteValueW(key.get(), std::to_wstring(index).c_str()) };
            if (ERROR_FILE_NOT_FOUND == status) break;
            if (ERROR_SUCCESS != status) THROW_WIN32(status);
        }
    }
}
