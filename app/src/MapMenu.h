#pragma once
// Fills a ComboBox with drum maps grouped by maker (one sub-menu per vendor), optionally filtered
// by a search string. Item id = index into `maps` + 1.
#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

#include "metalidim/DrumMap.h"

inline int fillMapCombo(juce::ComboBox& box, const std::vector<mdm::DrumMap>& maps, const std::string& selectedId,
                        const juce::String& filter = {}) {
    box.clear(juce::dontSendNotification);
    auto* root = box.getRootMenu();
    std::map<juce::String, juce::PopupMenu> byVendor;
    std::vector<int> top;
    int matches = 0;
    for (size_t i = 0; i < maps.size(); ++i) {
        const auto& m = maps[i];
        const juce::String name(m.name), vendor(m.vendor);
        if (filter.isNotEmpty() && !name.containsIgnoreCase(filter) && !vendor.containsIgnoreCase(filter)) continue;
        ++matches;
        const int id = static_cast<int>(i) + 1;
        if (m.id == "gm" || !m.isFactory) top.push_back(id);
        else byVendor[vendor].addItem(id, name);
    }
    for (int id : top) {
        const auto& m = maps[static_cast<size_t>(id - 1)];
        root->addItem(id, juce::String(m.name) + (m.isFactory ? "" : "  (my map)"));
    }
    if (!top.empty() && !byVendor.empty()) root->addSeparator();
    if (filter.isNotEmpty() && matches <= 30) {
        // Few results: show them flat so they are one click away.
        for (auto& [vendor, menu] : byVendor)
            for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
                root->addItem(it.getItem().itemID, it.getItem().text + "  (" + vendor + ")");
    } else {
        for (auto& [vendor, menu] : byVendor) root->addSubMenu(vendor, menu);
    }
    for (size_t i = 0; i < maps.size(); ++i)
        if (maps[i].id == selectedId) box.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
    return matches;
}
