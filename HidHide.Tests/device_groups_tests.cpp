// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "DeviceGroups.h"

using namespace HidHide;

namespace
{
    // A wheel with two HID devices whose container can be hidden, and a pad with an XInput node whose container can't
    DevicePaths const Wheel{ L"USB\\WHEEL", true, {}, { L"HID\\WHEEL1", L"HID\\WHEEL2" } };
    DevicePaths const Pad{ L"USB\\PAD", false, { L"USB\\PAD_XUSB" }, { L"HID\\PAD" } };
    DevicePaths const Mouse{ L"", false, {}, { L"HID\\MOUSE" } };
    std::vector<DevicePaths> const AllDevices{ Wheel, Pad, Mouse };

    DeviceGroup RacingGroup()
    {
        DeviceGroup group{ L"Racing", {}, {} };
        AddDeviceToGroup(group, Wheel, {});
        AddDeviceToGroup(group, Pad, {});
        return (group);
    }
}

TEST(DeviceGroups, HideGroup_onlyAffectsItsDevices)
{
    DeviceGroups groups{ RacingGroup() };
    std::set<std::wstring> blacklist{ L"HID\\MOUSE", L"HID\\UNKNOWN" };
    SetGroupHidden(groups[0], true);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ((std::set<std::wstring>{ L"HID\\MOUSE", L"HID\\UNKNOWN", L"USB\\WHEEL", L"HID\\WHEEL1", L"HID\\WHEEL2", L"USB\\PAD_XUSB", L"HID\\PAD" }), blacklist);

    SetGroupHidden(groups[0], false);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ((std::set<std::wstring>{ L"HID\\MOUSE", L"HID\\UNKNOWN" }), blacklist);
}

TEST(DeviceGroups, GroupHiddenState_followsItsReferences)
{
    auto group{ RacingGroup() };
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(group, AllDevices));
    SetGroupDeviceHidden(group, Wheel, { L"HID\\WHEEL1" });
    EXPECT_EQ(HiddenState::SOME, GroupDeviceHiddenState(group, Wheel));
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(group, AllDevices));
    SetGroupDeviceHidden(group, Wheel, Wheel.children);
    EXPECT_EQ(HiddenState::ALL, GroupDeviceHiddenState(group, Wheel));
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(group, AllDevices));
    SetGroupHidden(group, true);
    EXPECT_EQ(HiddenState::ALL, GroupHiddenState(group, AllDevices));
}

TEST(DeviceGroups, GroupHiddenState_emptyGroup)
{
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(DeviceGroup{ L"Empty", {}, {} }, AllDevices));
}

TEST(DeviceGroups, SharedDevice_isHiddenOnlyWhenNoGroupShowsIt)
{
    DeviceGroups groups{ RacingGroup(), DeviceGroup{ L"Other", {}, {} } };
    AddDeviceToGroup(groups[1], Pad, {});
    std::set<std::wstring> blacklist;

    SetGroupHidden(groups[0], true);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Wheel, blacklist));
    EXPECT_EQ(HiddenState::NONE, DeviceHiddenState(Pad, blacklist));
    EXPECT_EQ(HiddenState::ALL, GroupHiddenState(groups[0], AllDevices));
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(groups[1], AllDevices));

    // The outcome is consistent so the groups are free to differ
    EXPECT_FALSE(ReconcileGroups(groups, AllDevices, blacklist));

    SetGroupHidden(groups[1], true);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Pad, blacklist));

    SetGroupHidden(groups[0], false);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_TRUE(blacklist.empty());
}

TEST(DeviceGroups, SharedDevice_removingTheLastVisibleReferenceHidesIt)
{
    DeviceGroups groups{ RacingGroup(), DeviceGroup{ L"Other", {}, {} } };
    AddDeviceToGroup(groups[1], Pad, {});
    std::set<std::wstring> blacklist;
    SetGroupHidden(groups[0], true);
    ApplyGroups(groups, AllDevices, blacklist);
    RemoveDeviceFromGroup(groups[1], Pad);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Pad, blacklist));

    // Without any reference left the device stays as it is
    RemoveDeviceFromGroup(groups[0], Pad);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Pad, blacklist));
}

TEST(DeviceGroups, AddDevice_adoptsItsCurrentState)
{
    std::set<std::wstring> blacklist;
    HideDevice(Wheel, blacklist);
    auto const before{ blacklist };
    DeviceGroups groups{ DeviceGroup{ L"Group", {}, {} } };
    AddDeviceToGroup(groups[0], Wheel, blacklist);
    AddDeviceToGroup(groups[0], Pad, blacklist);
    ApplyGroups(groups, AllDevices, blacklist);
    EXPECT_EQ(before, blacklist);
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(groups[0], AllDevices));
}

TEST(DeviceGroups, Reconcile_appliesOtherChangesToAllGroups)
{
    DeviceGroups groups{ RacingGroup(), DeviceGroup{ L"Other", {}, {} } };
    AddDeviceToGroup(groups[1], Pad, {});
    std::set<std::wstring> blacklist;
    HideDevice(Pad, blacklist);
    EXPECT_TRUE(ReconcileGroups(groups, AllDevices, blacklist));
    EXPECT_EQ(HiddenState::ALL, GroupHiddenState(groups[1], AllDevices));
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(groups[0], AllDevices));
    EXPECT_FALSE(ReconcileGroups(groups, AllDevices, blacklist));

    ShowDevice(Pad, blacklist);
    EXPECT_TRUE(ReconcileGroups(groups, AllDevices, blacklist));
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(groups[0], AllDevices));
}

TEST(DeviceGroups, DeviceHiddenState_containerOrXusbHidesTheWholeDevice)
{
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Wheel, { L"USB\\WHEEL" }));
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Pad, { L"USB\\PAD_XUSB" }));
    EXPECT_EQ(HiddenState::NONE, DeviceHiddenState(Mouse, { L"" }));
}

TEST(DeviceGroups, RemoveDevice)
{
    auto group{ RacingGroup() };
    RemoveDeviceFromGroup(group, Wheel);
    EXPECT_FALSE(GroupContainsDevice(group, Wheel));
    EXPECT_TRUE(GroupContainsDevice(group, Pad));
}

TEST(DeviceGroups, Names)
{
    EXPECT_EQ(L"Sim Racing", NormalizeGroupName(L"  Sim\tRacing \r\n"));
    EXPECT_FALSE(GroupNameIsValid(NormalizeGroupName(L"   ")));
    EXPECT_FALSE(GroupNameIsValid(std::wstring(MaximumGroupNameLength + 1, L'x')));

    DeviceGroups const groups{ RacingGroup() };
    EXPECT_TRUE(GroupNameIsInUse(groups, L"RACING", 1));
    EXPECT_FALSE(GroupNameIsInUse(groups, L"RACING", 0)); // Renaming a group to itself
    EXPECT_FALSE(GroupNameIsInUse(groups, L"Race", 1));
}
