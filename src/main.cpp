#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/modify/AppDelegate.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <chrono>
#include <filesystem>

using namespace geode::prelude;
namespace fs = std::filesystem;

static int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}

// Copies the save files into a numbered folder; 1 is the newest.
static void backupLocal() {
    auto keep = Mod::get()->getSettingValue<int64_t>("backups");
    if (keep <= 0) return;

    GameManager::get()->save(false);
    LocalLevelManager::get()->save(false);

    std::error_code ec;
\    fs::path root = fs::path(Mod::get()->getSaveDir().native()) / "backups";
    fs::path game = fs::path(dirs::getSaveDir().native());

    for (int64_t i = 20; i >= keep; i--) fs::remove_all(root / std::to_string(i), ec);
    for (int64_t i = keep - 1; i >= 1; i--) {
        fs::rename(root / std::to_string(i), root / std::to_string(i + 1), ec);
    }

    fs::create_directories(root / "1", ec);
    for (auto name : { "CCGameManager.dat", "CCLocalLevels.dat" }) {
        fs::copy_file(game / name, root / "1" / name, fs::copy_options::overwrite_existing, ec);
        if (ec) log::warn("Could not back up {}: {}", name, ec.message());
    }
}

// Order is always: back up, load from account, then (if needed) save to account.
// Saving only after a successful load stops an older device overwriting newer data.
class Syncer : public CCObject, public GJAccountSyncDelegate, public GJAccountBackupDelegate {
    bool m_busy = false;
    bool m_wantLoad = true;
    bool m_wantUpload = false;
    int64_t m_lastRun = 0;
    int64_t m_started = 0;

    void finish() {
        auto account = GJAccountManager::get();
        if (account->m_syncDelegate == this) account->m_syncDelegate = nullptr;
        if (account->m_backupDelegate == this) account->m_backupDelegate = nullptr;
        m_busy = false;
    }

    static void notify(char const* text, NotificationIcon icon) {
        Notification::create(text, icon)->show();
    }

public:
    static Syncer* get() {
        static auto instance = new Syncer();
        return instance;
    }

    void requestLoad() { m_wantLoad = true; }
    void requestUpload() { m_wantUpload = true; }

    void tick(float) {
        if (m_busy) {
            if (now() - m_started > 180) finish();
            return;
        }
        if (!Mod::get()->getSettingValue<bool>("auto-sync")) return;

        // Never touch save data during a level, in the editor, or mid-transition.
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || PlayLayer::get() || LevelEditorLayer::get()) return;
        if (typeinfo_cast<CCTransitionScene*>(scene)) return;
        if (scene->getChildByType<AccountLayer>(0)) return;

        auto account = GJAccountManager::get();
        if (account->m_accountID <= 0) return;
        if (account->m_syncDelegate || account->m_backupDelegate) return;

        auto interval = Mod::get()->getSettingValue<int64_t>("interval") * 60;
        bool due = now() - m_lastRun >= interval;
        // 30 second gap so we don't hammer the servers.
        if (now() - m_lastRun < 30 || !(due || m_wantLoad || m_wantUpload)) return;

        backupLocal();
        m_busy = true;
        m_wantLoad = false;
        m_started = m_lastRun = now();
        account->m_syncDelegate = this;
        if (!account->getAccountSyncURL()) finish();
    }

    void syncAccountFinished() override {
        auto account = GJAccountManager::get();
        account->m_syncDelegate = nullptr;
        if (!m_wantUpload) {
            notify("Account loaded", NotificationIcon::Success);
            return finish();
        }
        account->m_backupDelegate = this;
        if (!account->getAccountBackupURL()) finish();
    }

    void syncAccountFailed(BackupAccountError, int response) override {
        log::warn("Load failed: {}", response);
        notify("Sync: load failed", NotificationIcon::Error);
        finish();
    }

    void backupAccountFinished() override {
        m_wantUpload = false;
        notify("Account synced", NotificationIcon::Success);
        finish();
    }

    void backupAccountFailed(BackupAccountError, int response) override {
        log::warn("Save failed: {}", response);
        notify("Sync: save failed", NotificationIcon::Error);
        finish();
    }
};

$on_game(Loaded) {
    CCDirector::get()->getScheduler()->scheduleSelector(
        schedule_selector(Syncer::tick), Syncer::get(), 1.f, false
    );
}

class $modify(PlayLayer) {
    void onQuit() {
        PlayLayer::onQuit();
        backupLocal();
        Syncer::get()->requestUpload();
    }
};

class $modify(AppDelegate) {
    void applicationDidEnterBackground() {
        AppDelegate::applicationDidEnterBackground();
        backupLocal();
    }

    void applicationWillEnterForeground() {
        AppDelegate::applicationWillEnterForeground();
        Syncer::get()->requestLoad();
    }
};
