#pragma once
#include "hummingbird.hpp"
#include "Models.hpp"
#include "Rig.hpp"
#include "Story.hpp"
#include "Textures.hpp"
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace addies {

class TitleScene;
class ClassroomScene;
class BusScene;
class SlaughterhouseScene;

enum class SceneId { Title, Classroom, Bus, Slaughterhouse, Ending };
enum class UiMode { None, Title, Help, Slip, Ending, Quit };

struct PendingLine {
    std::string speaker;
    std::string text;
    float seconds = 3.0f;
};

// Top-level application: owns the scenes, menus, fade transitions, the talk
// anchor and the queued subtitle lines. Scenes call back into it for HUD state.
class Game {
public:
    Game();
    ~Game();

    void Init(hb::HummingbirdEngine& engine);
    void Update(float dt);
    void Render();

    hb::HummingbirdEngine& Engine() { return *engine_; }
    hb::WebGL3DRenderer& Renderer() { return engine_->Renderer(); }
    hb::InputManager& Input() { return engine_->Input(); }
    hb::SpatialAudio& Audio() { return engine_->Audio(); }
    hb::DialogueSystem& Dialogue() { return engine_->Dialogue(); }
    hb::Menu& Menus() { return engine_->Menus(); }
    ModelBank& Models() { return models_; }
    TextureLib& Textures() { return textures_; }
    hb::ProceduralTextures& ProcTex() { return *procTex_; }
    hb::FirstPersonController& Player() { return player_; }
    Names& NamesRef() { return names_; }
    SceneId CurrentScene() const { return scene_; }
    UiMode CurrentUi() const { return ui_; }
    float Time() const { return time_; }
    float SceneTime() const { return sceneTime_; }
    float FadeAlpha() const { return fadeAlpha_; }
    bool InGameplay() const {
        return scene_ == SceneId::Classroom || scene_ == SceneId::Bus || scene_ == SceneId::Slaughterhouse;
    }
    // Player input is allowed whenever a gameplay scene is live, no menu is up and the fade is done.
    bool AllowPlayerInput() const { return InGameplay() && ui_ == UiMode::None && fadePhase_ == 0; }

    void FadeTo(SceneId next, const std::string& label, float duration = 0.5f, float hold = 0.4f);
    void ShowTitleMenu();
    void ShowHelp();
    void ShowSlip();
    void ShowEndingMenu();
    void ShowQuitScreen();

    // Scenes with their own view transform (the moving bus) publish the camera used for world-space overlays.
    void SetViewCamera(const hb::Camera& cam) {
        viewCam_ = cam;
        viewCamValid_ = true;
    }

    // HUD helpers cache values because every call crosses into JS.
    void SetObjective(const std::string& tag, const std::string& text);
    void SetPrompt(bool visible, const std::string& key, const std::string& label, const std::string& key2 = "",
                   const std::string& label2 = "");

    // Dialogue entry points. `place`: 0 classroom, 1 bus, 2 slaughterhouse.
    void StartTalk(int charId, int place, const hb::Vec3& anchor, float range, bool busAddie = false);
    void StartTalkNodes(std::vector<hb::DialogueNode> nodes, int startIndex, const hb::Vec3& anchor, float range);
    void QueueLine(const std::string& speaker, const std::string& text, float seconds, bool urgent = false);
    void Shout(const hb::Vec3& worldPos, const std::string& text, float seconds, float scale = 1.0f);

    void SetDebugExtra(const std::string& extra) { debugExtra_ = extra; }
    float Rand01();
    void PlayBlip(float frequency, float duration, float volume);
    void PlayMenuClick();

private:
    void BuildProcTextures();
    void EnterScene(SceneId id);
    void UpdateUi();
    void UpdateFade(float dt);
    void UpdateDialogue(float dt);
    void UpdateShout(float dt, const hb::Camera& cam);
    void PublishDebug();

    hb::HummingbirdEngine* engine_ = nullptr;
    ModelBank models_;
    TextureLib textures_;
    std::unique_ptr<hb::ProceduralTextures> procTex_;
    hb::FirstPersonController player_;
    Names names_;
    std::unique_ptr<TitleScene> title_;
    std::unique_ptr<ClassroomScene> classroom_;
    std::unique_ptr<BusScene> bus_;
    std::unique_ptr<SlaughterhouseScene> slaughter_;

    SceneId scene_ = SceneId::Title;
    UiMode ui_ = UiMode::Title;
    float time_ = 0.0f;
    float sceneTime_ = 0.0f;
    int talks_[CHAR_COUNT] = {};
    std::deque<PendingLine> lines_;
    struct TalkAnchor {
        bool active = false;
        hb::Vec3 pos;
        float range = 6.0f;
    } anchor_;

    std::string objTag_, objText_, promptKey_, promptLabel_, promptKey2_, promptLabel2_;
    bool promptVisible_ = false;
    bool crosshairVisible_ = false;
    bool hudVisible_ = false;

    int fadePhase_ = 0; // 0 idle, 1 out, 2 hold, 3 in
    float fadeT_ = 0.0f;
    float fadeDur_ = 0.5f;
    float fadeHold_ = 0.4f;
    SceneId fadeNext_ = SceneId::Title;
    std::string fadeLabel_;
    float fadeAlpha_ = 0.0f;

    bool shoutActive_ = false;
    hb::Vec3 shoutPos_;
    std::string shoutText_;
    float shoutT_ = 0.0f;
    float shoutDur_ = 0.0f;
    float shoutScale_ = 1.0f;

    std::string debugExtra_;
    hb::Camera viewCam_;
    bool viewCamValid_ = false;
    uint32_t rng_ = 0x51A0BEEFu;
    int debugFrame_ = 0;
};

} // namespace addies
