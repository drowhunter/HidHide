// SPDX-License-Identifier: MIT
// DeviceGroups.cpp
#include "DeviceGroups.h"

#include <algorithm>
#include <cwctype>

namespace
{
    // Is the human interface device hidden, either by itself or because the device as a whole is hidden?
    bool ChildHidden(HidHide::DevicePaths const& device, std::wstring const& child, std::set<std::wstring> const& blacklist)
    {
        return ((0 != blacklist.count(child)) || (HidHide::HiddenState::ALL == HidHide::DeviceHiddenState(device, blacklist)));
    }

    HidHide::HiddenState CombinedState(bool anyHidden, bool anyShown)
    {
        if (!anyHidden) return (HidHide::HiddenState::NONE);
        return (anyShown ? HidHide::HiddenState::SOME : HidHide::HiddenState::ALL);
    }
}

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

    void AddDeviceToGroup(DeviceGroup& group, DevicePaths const& device, std::set<std::wstring> const& blacklist)
    {
        for (auto const& path : device.children)
        {
            if ((group.deviceInstancePaths.emplace(path).second) && (ChildHidden(device, path, blacklist))) group.hiddenPaths.emplace(path);
        }
    }

    void RemoveDeviceFromGroup(DeviceGroup& group, DevicePaths const& device)
    {
        for (auto const& path : device.children)
        {
            group.deviceInstancePaths.erase(path);
            group.hiddenPaths.erase(path);
        }
    }

    void SetGroupHidden(DeviceGroup& group, bool hidden)
    {
        if (hidden) group.hiddenPaths = group.deviceInstancePaths; else group.hiddenPaths.clear();
    }

    void SetGroupDeviceHidden(DeviceGroup& group, DevicePaths const& device, std::set<std::wstring> const& hiddenChildren)
    {
        for (auto const& path : device.children)
        {
            if (0 == group.deviceInstancePaths.count(path)) continue;
            if (0 != hiddenChildren.count(path)) group.hiddenPaths.emplace(path); else group.hiddenPaths.erase(path);
        }
    }

    HiddenState GroupDeviceHiddenState(DeviceGroup const& group, DevicePaths const& device)
    {
        auto anyHidden{ false };
        auto anyShown{ false };
        for (auto const& path : device.children)
        {
            if (0 == group.deviceInstancePaths.count(path)) continue;
            if (0 != group.hiddenPaths.count(path)) anyHidden = true; else anyShown = true;
        }
        return (CombinedState(anyHidden, anyShown));
    }

    HiddenState GroupHiddenState(DeviceGroup const& group, std::vector<DevicePaths> const& devices)
    {
        auto anyHidden{ false };
        auto anyShown{ false };
        for (auto const& device : devices)
        {
            if (!GroupContainsDevice(group, device)) continue;
            auto const state{ GroupDeviceHiddenState(group, device) };
            if (HiddenState::NONE != state) anyHidden = true;
            if (HiddenState::ALL  != state) anyShown  = true;
        }
        return (CombinedState(anyHidden, anyShown));
    }

    void ApplyGroups(DeviceGroups const& groups, std::vector<DevicePaths> const& devices, std::set<std::wstring>& blacklist)
    {
        for (auto const& device : devices)
        {
            // Hide the parts for which there is no group left that shows them
            auto changed{ false };
            std::set<std::wstring> hidden;
            for (auto const& path : device.children)
            {
                auto const isHidden{ ChildHidden(device, path, blacklist) };
                auto const inAnyGroup{ std::any_of(std::begin(groups), std::end(groups), [&path](DeviceGroup const& group) { return (0 != group.deviceInstancePaths.count(path)); }) };
                auto const shownByAnyGroup{ std::any_of(std::begin(groups), std::end(groups), [&path](DeviceGroup const& group) { return ((0 != group.deviceInstancePaths.count(path)) && (0 == group.hiddenPaths.count(path))); }) };
                auto const hide{ inAnyGroup ? (!shownByAnyGroup) : isHidden };
                if (hide) hidden.emplace(path);
                if (hide != isHidden) changed = true;
            }
            if (!changed) continue;

            ShowDevice(device, blacklist);
            if (hidden.size() == device.children.size()) HideDevice(device, blacklist); else blacklist.insert(std::begin(hidden), std::end(hidden));
        }
    }

    bool ReconcileGroups(DeviceGroups& groups, std::vector<DevicePaths> const& devices, std::set<std::wstring> const& blacklist)
    {
        auto changed{ false };
        for (auto const& device : devices)
        {
            // Include the parts of a device that weren't known at the time it was added to the group
            for (auto& group : groups)
            {
                if (!GroupContainsDevice(group, device)) continue;
                auto const size{ group.deviceInstancePaths.size() };
                AddDeviceToGroup(group, device, blacklist);
                if (size != group.deviceInstancePaths.size()) changed = true;
            }

            for (auto const& path : device.children)
            {
                std::vector<DeviceGroup*> members;
                for (auto& group : groups) if (0 != group.deviceInstancePaths.count(path)) members.emplace_back(&group);
                if (members.empty()) continue;

                // Groups may differ as long as the outcome matches the actual state
                auto const isHidden{ ChildHidden(device, path, blacklist) };
                auto const hiddenByAll{ std::all_of(std::begin(members), std::end(members), [&path](DeviceGroup const* group) { return (0 != group->hiddenPaths.count(path)); }) };
                if (isHidden == hiddenByAll) continue;
                for (auto const group : members) if (isHidden) group->hiddenPaths.emplace(path); else group->hiddenPaths.erase(path);
                changed = true;
            }
        }
        return (changed);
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
