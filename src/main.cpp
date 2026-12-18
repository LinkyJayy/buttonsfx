#include <Geode/Geode.hpp>
#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/fmod/fmod.hpp>

using namespace geode::prelude;

namespace {
    // The loaded click sound, and the path it was loaded from. The sound is
    // reloaded whenever the "sound-file" setting points somewhere else.
    FMOD::Sound* g_sound = nullptr;
    std::string g_soundPath;

    std::string defaultSoundPath() {
        return (Mod::get()->getResourcesDir() / "button.wav").string();
    }

    std::string chosenSoundPath() {
        auto path = Mod::get()->getSettingValue<asp::fs::Path>("sound-file");
        if (path.string().empty() || !path.isFile()) {
            return defaultSoundPath();
        }
        return path.string();
    }

    FMOD::Sound* loadSound(FMOD::System* system, std::string const& path) {
        FMOD::Sound* sound = nullptr;
        // FMOD takes UTF-8 paths on every platform.
        if (system->createSound(path.c_str(), FMOD_DEFAULT, nullptr, &sound) != FMOD_OK) {
            return nullptr;
        }
        return sound;
    }

    FMOD::Sound* getClickSound(FMOD::System* system) {
        auto path = chosenSoundPath();
        if (g_sound && path == g_soundPath) {
            return g_sound;
        }

        if (g_sound) {
            g_sound->release();
            g_sound = nullptr;
        }

        g_sound = loadSound(system, path);
        if (!g_sound && path != defaultSoundPath()) {
            log::warn("Could not load sound file \"{}\", using the default sound", path);
            path = defaultSoundPath();
            g_sound = loadSound(system, path);
        }
        if (!g_sound) {
            log::error("Could not load sound file \"{}\"", path);
        }
        g_soundPath = path;
        return g_sound;
    }

    // True while a level is being played, or while the editor is playtesting.
    bool isInGameplay() {
        if (PlayLayer::get()) {
            return true;
        }
        if (auto editor = LevelEditorLayer::get()) {
            return editor->m_playbackMode != PlaybackMode::Not;
        }
        return false;
    }

    void playClickSound() {
        if (!Mod::get()->getSettingValue<bool>("enabled") || isInGameplay()) {
            return;
        }

        auto engine = FMODAudioEngine::sharedEngine();
        if (!engine || !engine->m_system) {
            return;
        }

        auto volume = engine->m_sfxVolume * Mod::get()->getSettingValue<int64_t>("volume") / 100.f;
        if (volume <= 0.f) {
            return;
        }

        auto sound = getClickSound(engine->m_system);
        if (!sound) {
            return;
        }

        FMOD::Channel* channel = nullptr;
        if (engine->m_system->playSound(sound, nullptr, true, &channel) == FMOD_OK && channel) {
            channel->setVolume(volume);
            channel->setPaused(false);
        }
    }
}

class $modify(ButtonSFXMenuItem, CCMenuItemSpriteExtra) {
    void activate() {
        // Play before calling the original: the button's callback may start a
        // level, and the click that starts it should still make a sound.
        if (this->isEnabled()) {
            playClickSound();
        }
        CCMenuItemSpriteExtra::activate();
    }
};
