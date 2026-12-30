// SPDX-License-Identifier: MIT
// DeviceGroupStorage.cpp
#include "stdafx.h"
#include "DeviceGroupStorage.h"
#include "Utils.h"
#include "Logging.h"

namespace
{
    // Every group is a multi-string value, named after its position, holding the group name followed by its device instance paths
    // The device instance paths hidden by the group are in a second multi-string value with a suffix
    constexpr auto DeviceGroupsKey{ L"Software\\Nefarius Software Solutions e.U.\\HidHide\\DeviceGroups" };
    constexpr auto HiddenSuffix{ L".hidden" };

    typedef std::unique_ptr<std::remove_pointer<HKEY>::type, decltype(&::RegCloseKey)> CloseKeyPtr;

    // Read a multi-string value; returns false when it doesn't exist and an empty list when it is of another type
    bool ReadStrings(_In_ std::wstring const& valueName, _Out_ std::vector<std::wstring>& strings)
    {
        strings.clear();
        DWORD size{};
        auto status{ ::RegGetValueW(HKEY_CURRENT_USER, DeviceGroupsKey, valueName.c_str(), RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &size) };
        if (ERROR_FILE_NOT_FOUND == status) return (false);
        if (ERROR_UNSUPPORTED_TYPE == status) return (true);
        if (ERROR_SUCCESS != status) THROW_WIN32(status);

        // Two additional characters ensure that the list is always terminated
        std::vector<WCHAR> buffer((size / sizeof(WCHAR)) + 2);
        size = static_cast<DWORD>(buffer.size() * sizeof(WCHAR));
        status = ::RegGetValueW(HKEY_CURRENT_USER, DeviceGroupsKey, valueName.c_str(), RRF_RT_REG_MULTI_SZ, nullptr, buffer.data(), &size);
        if (ERROR_SUCCESS != status) THROW_WIN32(status);
        for (LPCWSTR it{ buffer.data() }; (UNICODE_NULL != *it); it += (::wcslen(it) + 1)) strings.emplace_back(it);
        return (true);
    }

    void WriteStrings(_In_ HKEY key, _In_ std::wstring const& valueName, _In_ std::vector<std::wstring> const& strings)
    {
        std::vector<WCHAR> buffer;
        for (auto const& value : strings) buffer.insert(std::end(buffer), value.c_str(), value.c_str() + value.size() + 1);
        buffer.emplace_back(UNICODE_NULL);
        if (auto const status{ ::RegSetValueExW(key, valueName.c_str(), 0, REG_MULTI_SZ, reinterpret_cast<BYTE const*>(buffer.data()), static_cast<DWORD>(buffer.size() * sizeof(WCHAR))) }; (ERROR_SUCCESS != status)) THROW_WIN32(status);
    }

    // Returns false when the value doesn't exist
    bool DeleteValue(_In_ HKEY key, _In_ std::wstring const& valueName)
    {
        auto const status{ ::RegDeleteValueW(key, valueName.c_str()) };
        if (ERROR_FILE_NOT_FOUND == status) return (false);
        if (ERROR_SUCCESS != status) THROW_WIN32(status);
        return (true);
    }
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
            std::vector<std::wstring> strings;
            if (!ReadStrings(valueName, strings)) break;
            if (strings.empty()) continue;

            // Skip anything that couldn't have been written by us
            DeviceGroup group;
            group.name = NormalizeGroupName(strings.front());
            if ((!GroupNameIsValid(group.name)) || (GroupNameIsInUse(result, group.name, result.size()))) continue;
            group.deviceInstancePaths.insert(std::next(std::begin(strings)), std::end(strings));
            ReadStrings((valueName + HiddenSuffix), strings);
            for (auto const& path : strings) if (0 != group.deviceInstancePaths.count(path)) group.hiddenPaths.emplace(path);
            result.emplace_back(group);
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
            auto const& group{ groups.at(index) };
            std::vector<std::wstring> strings{ group.name };
            strings.insert(std::end(strings), std::begin(group.deviceInstancePaths), std::end(group.deviceInstancePaths));
            WriteStrings(key.get(), std::to_wstring(index), strings);
            WriteStrings(key.get(), (std::to_wstring(index) + HiddenSuffix), std::vector<std::wstring>(std::begin(group.hiddenPaths), std::end(group.hiddenPaths)));
        }

        // Remove the values left behind by groups that no longer exist
        for (size_t index{ groups.size() }; ; index++)
        {
            DeleteValue(key.get(), (std::to_wstring(index) + HiddenSuffix));
            if (!DeleteValue(key.get(), std::to_wstring(index))) break;
        }
    }
}
