// SPDX-License-Identifier: MIT
// DeviceGroups.cpp
#include "DeviceGroups.h"

#include <algorithm>
#include <cwctype>

namespace HidHide
{
    void HideDevice(DevicePaths const& device, std::set<std::wstring>& blacklist)
    {
        if ((device.baseContainerCanBeHidden) && (!device.baseContainer.empty())) blacklist.emplace(device.baseContainer);
        blacklist.insert(std::begin(device.xusb), std::end(device.xusb));
        blacklist.insert(std::begin(device.children), std::end(device.children));
    }

    void ShowDevice(DevicePaths const& device, std::set<std::wstring>& blacklist)
    {
        blacklist.erase(device.baseContainer);
        for (auto const& path : device.xusb) blacklist.erase(path);
        for (auto const& path : device.children) blacklist.erase(path);
    }

    HiddenState DeviceHiddenState(DevicePaths const& device, std::set<std::wstring> const& blacklist)
    {
        auto const isBlacklisted{ [&blacklist](std::wstring const& path) { return ((!path.empty()) && (0 != blacklist.count(path))); } };

        // Hiding the base container or its XInput node affects the device as a whole
        if ((isBlacklisted(device.baseContainer)) || (std::any_of(std::begin(device.xusb), std::end(device.xusb), isBlacklisted))) return (HiddenState::ALL);

        auto const count{ std::count_if(std::begin(device.children), std::end(device.children), isBlacklisted) };
        if (0 == count) return (HiddenState::NONE);
        return ((static_cast<std::size_t>(count) == device.children.size()) ? HiddenState::ALL : HiddenState::SOME);
    }

    bool GroupContainsDevice(DeviceGroup const& group, DevicePaths const& device)
    {
        return (std::any_of(std::begin(device.children), std::end(device.children), [&group](std::wstring const& path) { return (0 != group.deviceInstancePaths.count(path)); }));
    }

    void AddDeviceToGroup(DeviceGroup& group, DevicePaths const& device)
    {
        group.deviceInstancePaths.insert(std::begin(device.children), std::end(device.children));
    }

    void RemoveDeviceFromGroup(DeviceGroup& group, DevicePaths const& device)
    {
        for (auto const& path : device.children) group.deviceInstancePaths.erase(path);
    }

    void SetGroupHidden(DeviceGroup const& group, std::vector<DevicePaths> const& devices, bool hidden, std::set<std::wstring>& blacklist)
    {
        for (auto const& device : devices)
        {
            if (!GroupContainsDevice(group, device)) continue;
            if (hidden) HideDevice(device, blacklist); else ShowDevice(device, blacklist);
        }
    }

    HiddenState GroupHiddenState(DeviceGroup const& group, std::vector<DevicePaths> const& devices, std::set<std::wstring> const& blacklist)
    {
        auto anyHidden{ false };
        auto anyShown{ false };
        for (auto const& device : devices)
        {
            if (!GroupContainsDevice(group, device)) continue;
            auto const state{ DeviceHiddenState(device, blacklist) };
            if (HiddenState::NONE != state) anyHidden = true;
            if (HiddenState::ALL  != state) anyShown  = true;
        }
        if (!anyHidden) return (HiddenState::NONE);
        return (anyShown ? HiddenState::SOME : HiddenState::ALL);
    }

    std::wstring NormalizeGroupName(std::wstring const& name)
    {
        auto result{ name };
        std::replace_if(std::begin(result), std::end(result), [](wchar_t value) { return (0 != std::iswcntrl(value)); }, L' ');
        auto const notSpace{ [](wchar_t value) { return (0 == std::iswspace(value)); } };
        result.erase(std::begin(result), std::find_if(std::begin(result), std::end(result), notSpace));
        result.erase(std::find_if(std::rbegin(result), std::rend(result), notSpace).base(), std::end(result));
        return (result);
    }

    bool GroupNameIsValid(std::wstring const& name)
    {
        return ((!name.empty()) && (name.size() <= MaximumGroupNameLength));
    }

    bool GroupNameIsInUse(DeviceGroups const& groups, std::wstring const& name, std::size_t ignoreIndex)
    {
        for (std::size_t index{}; (index < groups.size()); index++)
        {
            auto const& other{ groups.at(index).name };
            if ((index != ignoreIndex) && (other.size() == name.size()) && (std::equal(std::begin(other), std::end(other), std::begin(name), [](wchar_t lhs, wchar_t rhs) { return (std::towlower(lhs) == std::towlower(rhs)); }))) return (true);
        }
        return (false);
    }
}
