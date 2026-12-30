#include <Geode/Geode.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <random>
#include <vector>
#include <string>

using namespace geode::prelude;

static constexpr const char* GITHUB_RELEASES_API =
    "https://api.github.com/repos/C3DGD/challenge-wheel/releases/latest";

struct ChallengeRoll {
    std::string difficulty;
    std::string rule;
    bool oppsMode = false;
};

struct ModState {
    bool menuOpen = false;
    bool oppsMode = false; // false = Co-op, true = Opps (Versus)
    int player1Wins = 0;
    int player2Wins = 0;
    int currentAttempts = 0;
    int currentBestPercent = 0;
    ChallengeRoll lastRoll;
    std::vector<ChallengeRoll> spinHistory;
    bool updateReady = false;
    std::string latestVersion = "";
};

static ModState g_state;

static ChallengeRoll spinChallenge() {
    static const std::vector<std::string> difficulties = {
        "Auto", "Easy", "Normal", "Hard", "Harder", "Insane", "Easy Demon", "Medium Demon"
    };
    static const std::vector<std::string> coopRules = {
        "Reach 30% together",
        "Reach 50% in under 30 attempts",
        "No practice mode run to 25%",
        "Swap turns every 10%"
    };
    static const std::vector<std::string> oppsRules = {
        "First to 35% wins",
        "Lowest attempts to 25% wins",
        "Play with Globed Death Link on",
        "One-hand run: farthest % wins"
    };

    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<size_t> diffDist(0, difficulties.size() - 1);
    const auto& rules = g_state.oppsMode ? oppsRules : coopRules;
    std::uniform_int_distribution<size_t> ruleDist(0, rules.size() - 1);

    ChallengeRoll roll{
        difficulties[diffDist(rng)],
        rules[ruleDist(rng)],
        g_state.oppsMode
    };
    g_state.lastRoll = roll;
    g_state.spinHistory.push_back(roll);
    if (g_state.spinHistory.size() > 10) {
        g_state.spinHistory.erase(g_state.spinHistory.begin());
    }
    return roll;
}

class WheelMenuPopup : public Popup {
protected:
    CCLabelBMFont* m_rollLabel = nullptr;
    CCLabelBMFont* m_statsLabel = nullptr;
    CCLabelBMFont* m_modeLabel = nullptr;
    CCLabelBMFont* m_historyLabel = nullptr;

    std::string formatHistory() const {
        if (g_state.spinHistory.empty()) {
            return "History: None yet";
        }
        const auto& recent = g_state.spinHistory.back();
        return fmt::format(
            "Last Roll ({}): {} | {} [Total: {}]",
            recent.oppsMode ? "Opps" : "Co-op",
            recent.difficulty,
            recent.rule,
            g_state.spinHistory.size()
        );
    }

    bool init() {
        if (!Popup::init(380.f, 250.f)) return false;

        this->setTitle("Sibling Challenge Wheel");
        auto winSize = m_mainLayer->getContentSize();

        m_modeLabel = CCLabelBMFont::create(
            g_state.oppsMode ? "Mode: OPPS (Versus)" : "Mode: CO-OP",
            "goldFont.fnt"
        );
        m_modeLabel->setScale(0.5f);
        m_modeLabel->setPosition({ winSize.width / 2, winSize.height - 50.f });
        m_mainLayer->addChild(m_modeLabel);

        m_rollLabel = CCLabelBMFont::create(
            g_state.lastRoll.difficulty.empty()
                ? "Press SPIN to roll a challenge!"
                : fmt::format("{} - {}", g_state.lastRoll.difficulty, g_state.lastRoll.rule).c_str(),
            "bigFont.fnt"
        );
        m_rollLabel->setScale(0.35f);
        m_rollLabel->setPosition({ winSize.width / 2, winSize.height - 88.f });
        m_mainLayer->addChild(m_rollLabel);

        m_statsLabel = CCLabelBMFont::create(
            fmt::format(
                "P1: {} | P2: {}  |  Att: {}  Best: {}%",
                g_state.player1Wins, g_state.player2Wins,
                g_state.currentAttempts, g_state.currentBestPercent
            ).c_str(),
            "chatFont.fnt"
        );
        m_statsLabel->setPosition({ winSize.width / 2, winSize.height - 120.f });
        m_mainLayer->addChild(m_statsLabel);

        m_historyLabel = CCLabelBMFont::create(formatHistory().c_str(), "chatFont.fnt");
        m_historyLabel->setScale(0.75f);
        m_historyLabel->setPosition({ winSize.width / 2, winSize.height - 146.f });
        m_mainLayer->addChild(m_historyLabel);

        auto menu = CCMenu::create();
        menu->setPosition({ winSize.width / 2, 62.f });

        auto spinSpr = ButtonSprite::create("SPIN");
        auto spinBtn = CCMenuItemSpriteExtra::create(
            spinSpr, this, menu_selector(WheelMenuPopup::onSpin)
        );
        spinBtn->setPosition({ -75.f, 0.f });

        auto modeSpr = ButtonSprite::create("CO-OP / OPPS");
        modeSpr->setScale(0.8f);
        auto modeBtn = CCMenuItemSpriteExtra::create(
            modeSpr, this, menu_selector(WheelMenuPopup::onToggleMode)
        );
        modeBtn->setPosition({ 75.f, 0.f });

        menu->addChild(spinBtn);
        menu->addChild(modeBtn);
        m_mainLayer->addChild(menu);

        if (g_state.updateReady) {
            auto updLabel = CCLabelBMFont::create(
                fmt::format("Update {} ready! Restart GD.", g_state.latestVersion).c_str(),
                "goldFont.fnt"
            );
            updLabel->setScale(0.35f);
            updLabel->setPosition({ winSize.width / 2, 24.f });
            m_mainLayer->addChild(updLabel);
        }

        return true;
    }

    void onSpin(CCObject*) {
        auto roll = spinChallenge();
        m_rollLabel->setString(fmt::format("{} - {}", roll.difficulty, roll.rule).c_str());
        m_historyLabel->setString(formatHistory().c_str());
    }

    void onToggleMode(CCObject*) {
        g_state.oppsMode = !g_state.oppsMode;
        m_modeLabel->setString(g_state.oppsMode ? "Mode: OPPS (Versus)" : "Mode: CO-OP");
    }

public:
    void onClose(CCObject* sender) override {
        g_state.menuOpen = false;
        Popup::onClose(sender);
    }

    static WheelMenuPopup* create() {
        auto ret = new WheelMenuPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        static bool loggedEndpoint = false;
        if (!loggedEndpoint) {
            loggedEndpoint = true;
            log::info("Release update feed: {}", GITHUB_RELEASES_API);
        }
        return true;
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        g_state.currentAttempts++;
    }

    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        int pct = static_cast<int>(this->getCurrentPercent());
        if (pct > g_state.currentBestPercent) {
            g_state.currentBestPercent = pct;
        }
    }
};

class $modify(MyKeyboardDispatcher, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool isKeyDown, bool isKeyRepeat, double timestamp) {
        if (isKeyDown && !isKeyRepeat &&
            (key == enumKeyCodes::KEY_Control || key == enumKeyCodes::KEY_LeftControl || key == enumKeyCodes::KEY_RightControl)) {
            if (!g_state.menuOpen) {
                g_state.menuOpen = true;
                WheelMenuPopup::create()->show();
                return true;
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, isKeyDown, isKeyRepeat, timestamp);
    }
};
