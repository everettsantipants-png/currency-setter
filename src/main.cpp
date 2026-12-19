// ============================================================================
//  Currency Setter - main.cpp
//  Target: Geode v6.x, Geometry Dash 2.2091
//
//  WHAT IT DOES
//    Lets you set how many Diamonds and Mana Orbs you have, from the mod's
//    settings. Type a number, apply it, and the game's own counters change.
//
//  HOW IT WORKS
//    GD stores these as "stats" in GameStatsManager. Diamonds are stat 13 and
//    Mana Orbs are stat 14. We call the game's own setStat() (so its internal
//    bookkeeping stays consistent), then read the value back with getStat() to
//    prove the change took.
//
//  NOTES
//    * When you change a setting, the value is applied right away AND the mod
//      asks the game to write its save file immediately (the same routine the
//      game runs when it closes), so the new amounts survive a restart.
//    * Optional "Re-apply on Every Launch": if the amounts ever still revert,
//      turn this on and the mod sets them again each time the game starts.
//    * -1 means "leave this one alone" (that's the default).
//    * Stars, Moons, Coins and Demons are deliberately NOT included: those
//      count toward the online leaderboards.
//
//  Anything tagged "VERSION RISK" may need adjusting if GD/Geode updates.
// ============================================================================

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

using namespace geode::prelude;

namespace {

    // The setting value that means "don't change this one".
    constexpr int64_t UNCHANGED = -1;

    // Upper limit. Kept well below the 32-bit maximum (2,147,483,647) so the
    // game can still add rewards on top without the number wrapping negative.
    // Keep this in sync with "max" in mod.json.
    constexpr int64_t MAX_AMOUNT = 1000000000;

    // 1234567 -> "1,234,567"
    std::string withCommas(int64_t value) {
        std::string digits = std::to_string(value);
        std::string out;
        int count = 0;
        for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
            if (count > 0 && count % 3 == 0) out.insert(out.begin(), ',');
            out.insert(out.begin(), *it);
            ++count;
        }
        return out;
    }

    void showMessage(std::string const& text, NotificationIcon icon) {
        // `text` outlives the call; Notification copies the string.
        Notification::create(text, icon)->show();
    }

    // Asks the game to write its save files right now. This is the same routine
    // the game itself runs when it closes. `true` = finish before returning.
    // VERSION RISK: if this ever fails to build, remove the call; the values
    // will then be saved only when the game saves on its own.
    void forceSave() {
        if (auto* app = AppDelegate::get()) {
            app->trySaveGame(true);
        }
    }

    // Sets one stat. With notify = true it also reports the result on screen
    // and saves the game right away. (At launch we pass notify = false.)
    void applyStat(StatKey key, int64_t requested, std::string const& label, bool notify = true) {
        if (requested == UNCHANGED) return; // "leave alone"
        if (requested < 0) requested = 0;   // never go negative
        requested = std::min(requested, MAX_AMOUNT);

        auto* stats = GameStatsManager::sharedState();
        if (!stats) {
            if (notify) showMessage("Couldn't reach the game's stats. Try again from the main menu.", NotificationIcon::Error);
            return;
        }

        // VERSION RISK: stat keys are the StatKey numbers written as text
        // ("13" = Diamonds, "14" = Mana Orbs).
        std::string const statKey = std::to_string(static_cast<int>(key));

        int const before = stats->getStat(statKey.c_str());
        stats->setStat(statKey.c_str(), static_cast<int>(requested));
        int const after = stats->getStat(statKey.c_str());

        log::info("{}: {} -> {} (requested {})", label, before, after, requested);

        if (!notify) return;

        if (static_cast<int64_t>(after) == requested) {
            forceSave(); // make it stick across restarts
            showMessage(
                label + " set to " + withCommas(after) + " (was " + withCommas(before) + ")",
                NotificationIcon::Success
            );
        } else {
            showMessage(
                "Tried to set " + label + " to " + withCommas(requested) +
                " but the game reports " + withCommas(after) + ".",
                NotificationIcon::Warning
            );
        }
    }

} // namespace

// ----------------------------------------------------------------------------
//  React when the user changes a setting. (Nothing happens at startup.)
// ----------------------------------------------------------------------------
$on_mod(Loaded) {
    listenForSettingChanges<int64_t>("diamonds", [](int64_t value) {
        applyStat(StatKey::Diamonds, value, "Diamonds");
    });
    listenForSettingChanges<int64_t>("orbs", [](int64_t value) {
        applyStat(StatKey::Orbs, value, "Mana Orbs");
    });
}

// ----------------------------------------------------------------------------
//  OPTIONAL: re-apply the typed amounts once each time the game starts.
//  We wait for the main menu so the game has finished loading its save.
// ----------------------------------------------------------------------------
class $modify(CurrencyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        static bool done = false; // only the first main menu per launch
        if (!done) {
            done = true;
            if (Mod::get()->getSettingValue<bool>("reapply-on-launch")) {
                applyStat(StatKey::Diamonds, Mod::get()->getSettingValue<int64_t>("diamonds"), "Diamonds", false);
                applyStat(StatKey::Orbs, Mod::get()->getSettingValue<int64_t>("orbs"), "Mana Orbs", false);
            }
        }
        return true;
    }
};
