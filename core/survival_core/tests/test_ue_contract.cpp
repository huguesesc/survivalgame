// Static contract checks over the Unreal sources. This is text analysis on the host.
// It cannot replace UnrealHeaderTool, UnrealBuildTool or an Editor run.
#include "check.hpp"
#include "survival_core/slice.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>

namespace fs = std::filesystem;

namespace {
const fs::path repo = REPO_ROOT;
const fs::path module = repo / "unreal/Source/SurvivalGame";

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) std::cerr << "cannot read " << path << '\n';
    CHECK(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Comments may name a forbidden concept to explain its absence. Strings are kept.
std::string code(const fs::path& path) {
    const auto text = read(path);
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '"') {
            out += text[i++];
            while (i < text.size() && text[i] != '"') {
                if (text[i] == '\\' && i + 1 < text.size()) out += text[i++];
                out += text[i++];
            }
            if (i < text.size()) out += text[i];
        } else if (text.compare(i, 2, "//") == 0) {
            i = std::min(text.find('\n', i), text.size()) - 1;
        } else if (text.compare(i, 2, "/*") == 0) {
            i = std::min(text.find("*/", i), text.size() - 2) + 1;
        } else out += text[i];
    }
    return out;
}

unsigned count(const std::string& text, const std::string& pattern) {
    const std::regex re(pattern);
    return static_cast<unsigned>(std::distance(std::sregex_iterator(text.begin(), text.end(), re), {}));
}
bool has(const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; }

std::vector<std::string> enumerators(const std::string& text, const std::string& name) {
    std::smatch m;
    CHECK(std::regex_search(text, m, std::regex("enum class " + name + R"((?:\s*:\s*\w+)?\s*\{([^}]*)\})")));
    std::vector<std::string> out;
    const std::string body = m[1];
    const std::regex word(R"(\w+)");
    for (std::sregex_iterator it(body.begin(), body.end(), word), end; it != end; ++it) out.push_back(it->str());
    return out;
}

const std::vector<fs::path>& sources() {
    static const auto files = [] {
        std::vector<fs::path> out;
        for (const auto& entry : fs::recursive_directory_iterator(module))
            if (entry.path().extension() == ".h" || entry.path().extension() == ".cpp") out.push_back(entry.path());
        return out;
    }();
    return files;
}

bool forbidden_marker(const std::string& text) {
    static const std::regex re(R"((hit|kill|headshot)[_ ]?(marker|feed|confirm|indicator|notif|sound|score|count|event))",
                               std::regex::icase);
    return std::regex_search(text, re);
}

void test_reflection_macros() {
    unsigned types = 0;
    for (const auto& path : sources()) {
        const auto text = code(path);
        CHECK(std::count(text.begin(), text.end(), '{') == std::count(text.begin(), text.end(), '}'));
        if (path.extension() != ".h") continue;
        CHECK(text.find("#pragma once") < text.find("#include"));
        const auto reflected = count(text, R"(\b(UCLASS|USTRUCT|UINTERFACE)\()");
        types += reflected;
        // UINTERFACE also needs one body in its I-prefixed class.
        CHECK(count(text, R"(GENERATED_BODY\(\))") == reflected + count(text, R"(\bUINTERFACE\()"));
        if (reflected || has(text, "UENUM(")) {
            const auto generated = "#include \"" + path.stem().string() + ".generated.h\"";
            CHECK(has(text, generated) && text.rfind("#include") == text.find(generated)); // UHT wants it last.
        }
        CHECK(count(text, R"(UENUM\(BlueprintType\))") == count(text, R"(enum class E\w+\s*:\s*uint8)"));
        // Every pointer property is a tracked TObjectPtr.
        CHECK(count(text, R"(UPROPERTY\([^;]*?\)\s*[UA][A-Z]\w+\s*\*)") == 0);
    }
    CHECK(types >= 15);
}

void test_required_types() {
    const std::pair<const char*, const char*> required[] = {
        {"SurvivalCharacter.h", "class SURVIVALGAME_API ASurvivalCharacter : public ACharacter"},
        {"SurvivalPlayerController.h", "class SURVIVALGAME_API ASurvivalPlayerController : public APlayerController"},
        {"SurvivalBodycamComponent.h", "USurvivalBodycamComponent final : public UCameraComponent"},
        {"SurvivalSimulationSubsystem.h", "USurvivalSimulationSubsystem final : public UTickableWorldSubsystem"},
        {"SurvivalInteractable.h", "class SURVIVALGAME_API ISurvivalInteractable"},
        {"SurvivalInteractable.h", "USurvivalInteractableComponent final : public UActorComponent"},
        {"SurvivalInventoryViewModel.h", "USurvivalInventoryViewModel final : public UObject"},
        {"SurvivalCombatComponent.h", "USurvivalCombatComponent final : public UActorComponent"}};
    for (const auto& [file, declaration] : required) CHECK(has(code(module / "Public" / file), declaration));
    // Every interactable kind has an actor that selects it, and mirrors keep the core order.
    const auto actors = code(module / "Private/SurvivalInteractableActors.cpp");
    const auto mirror = code(module / "Public/SurvivalInteractable.h");
    const auto core = code(repo / "core/survival_core/include/survival_core/interaction.hpp");
    CHECK(enumerators(mirror, "ESurvivalInteractableKind") == enumerators(core, "InteractableKind"));
    CHECK(enumerators(mirror, "ESurvivalInteractionVerb") == enumerators(core, "InteractionVerb"));
    for (const auto& kind : enumerators(core, "InteractableKind"))
        CHECK(has(actors, "Interactable->Kind = ESurvivalInteractableKind::" + kind + ";"));
}

void test_no_combat_markers() { // D-008
    CHECK(forbidden_marker("ShowHitMarker") && forbidden_marker("kill_feed") && !forbidden_marker("FHitResult Hit"));
    auto files = sources();
    for (const char* header : {"bodycam.hpp", "slice.hpp", "inventory_projection.hpp", "interaction.hpp",
                               "ballistics.hpp", "ai_tactics.hpp", "ue_bridge.hpp", "audio_events.hpp"})
        files.push_back(repo / "core/survival_core/include/survival_core" / header);
    for (const auto& path : files) CHECK(!forbidden_marker(code(path)));
    // Presentation never sees a strike result.
    for (const auto& path : sources()) {
        const auto text = code(path);
        CHECK(!has(text, "Impact ") && !has(text, "strike(") && !has(text, "wound("));
    }
}

void test_combat_bridge() { // D-002, D-008
    const auto header = code(module / "Public/SurvivalCombatComponent.h");
    const auto body = code(module / "Private/SurvivalCombatComponent.cpp");
    const auto weapons = code(repo / "core/survival_core/include/survival_core/ballistics.hpp");
    const auto tactics = code(repo / "core/survival_core/include/survival_core/ai_tactics.hpp");
    CHECK(enumerators(header, "ESurvivalJam") == enumerators(weapons, "Jam"));
    CHECK(enumerators(header, "ESurvivalHandlingStep") == enumerators(weapons, "HandlingStep"));
    CHECK(enumerators(header, "ESurvivalInfectedTactic") == enumerators(tactics, "InfectedTactic"));
    CHECK(enumerators(header, "ESurvivalHumanTactic") == enumerators(tactics, "HumanTactic"));
    // Reads one const coordinator and never learns how a target is doing.
    CHECK(has(header, "const survival_core::SliceCoordinator* Slice() const;"));
    for (const char* secret : {"trauma", "shock", "blood", "patients", "shaken", "Health", "session()"})
        CHECK(!has(header, secret) && !has(body, secret));
    const auto character = code(module / "Private/SurvivalCharacter.cpp");
    CHECK(has(character, "CreateDefaultSubobject<USurvivalCombatComponent>") && has(character, "Sample.aim_heading = "));
}

void test_unified_inventory() { // D-021
    unsigned models = 0;
    for (const auto& path : sources())
        if (path.extension() == ".h") models += count(code(path), R"(class \w+ \w*Inventory\w*(ViewModel|Widget|Screen)\w*)");
    CHECK(models == 1);
    const auto header = code(module / "Public/SurvivalInventoryViewModel.h");
    const auto body = code(module / "Private/SurvivalInventoryViewModel.cpp");
    CHECK(count(header + body, "[Pp]ower") == 0); // Cannot branch on a state it never reads.
    CHECK(enumerators(header, "ESurvivalTelemetry") ==
          enumerators(code(repo / "core/survival_core/include/survival_core/inventory_projection.hpp"), "Telemetry"));
}

void test_shared_input() { // D-003
    const auto header = code(module / "Public/SurvivalInputConfig.h");
    const auto body = code(module / "Private/SurvivalInputConfig.cpp");
    const auto controller = code(module / "Private/SurvivalPlayerController.cpp");
    const auto buttons = enumerators(header, "ESurvivalButton");
    std::vector<std::string> mapped;
    const std::regex action(R"(survival_core::Action::(\w+))");
    for (std::sregex_iterator it(body.begin(), body.end(), action), end; it != end; ++it) mapped.push_back((*it)[1]);
    CHECK(mapped == buttons);
    // Four core actions are axes. Everything else has a button.
    const auto core = enumerators(code(repo / "core/survival_core/include/survival_core/input.hpp"), "Action");
    CHECK(core.size() == survival_core::action_count && core.size() == buttons.size() + 4);
    CHECK(std::equal(buttons.begin(), buttons.end(), core.begin() + 4));
    for (const auto& button : buttons)
        for (const char* device : {"Keys", "Pad"})
            CHECK(has(body, std::string("Map(") + device + ", " + button + ", EKeys::"));
    CHECK(count(controller, "BindSet\\(InputConfig->") == 2 && count(controller, "BindAction\\(") == 4);
    CHECK(has(controller, "Live->button(") && has(controller, "Live->axes("));
    CHECK(!has(controller, "AddControllerYawInput") && !has(controller, "IsInputKeyDown"));
}

void test_perspective_toggle() { // D-025
    const auto header = code(module / "Public/SurvivalBodycamComponent.h");
    const auto camera = code(module / "Private/SurvivalBodycamComponent.cpp");
    const auto character = code(module / "Private/SurvivalCharacter.cpp");
    // The core owns the mode. The adapter forwards it and keeps no copy.
    CHECK(has(character, "Frame.mode = Slice.perspective();"));
    for (const auto& path : sources()) CHECK(!has(code(path), "ThirdPersonChase"));
    const auto arm = code(module / "Private/SurvivalSpringArm.cpp");
    CHECK(has(character, "Bodycam->SetupAttachment(CameraArm, USpringArmComponent::SocketName)"));
    CHECK(has(arm, "UpdateDesiredArmLocation(false, false, false, 0.f)") && has(arm, "bCanEverTick = false"));
    CHECK(has(arm, "TargetArmLength = static_cast<float>(LengthCm)") && has(arm, "SocketOffset = FVector(0, ShoulderCm, 0)"));
    // Spring-arm settings reach the solver with the same editor limits as the core clamps.
    for (const char* limits : {R"(ClampMin="1.5", ClampMax="4")", R"(ClampMin="-0.8", ClampMax="0.8")"}) CHECK(has(header, limits));
    for (const char* setting : {"ChaseArmMetres", "ChaseShoulderMetres", "ChaseFieldOfView"}) CHECK(has(header, setting) && has(camera, setting));
    // Solve, sweep the solved boom, clamp, then place the camera.
    const auto step = camera.find("Solver.step("), sweep = camera.find("SweepSingleByChannel("),
               collide = camera.find("Solver.collide(Wall.Time)"), place = camera.find("Arm->ApplyPose(Eye, View, BoomLengthCm(), BoomShoulderCm())");
    CHECK(step < sweep && sweep < collide && collide < place && place != std::string::npos);
    CHECK(has(camera, "ECC_Camera") && has(camera, "GetAttachParentActor()"));
    // Reach and aim start at the eye in both views.
    CHECK(has(character, "Eye = Bodycam->GetEyeLocation()") && !has(character, "Bodycam->GetComponentLocation()"));
    CHECK(count(character, "SetOwnerNoSee\\(bHideBody\\)") == 2);
    // A wall may hide the world body but must never promote chase to the viewmodel.
    CHECK(has(character, "BodyVisibleCm = 85") && has(character, "FirstPerson || Bodycam->BoomLengthCm() < BodyVisibleCm"));
    CHECK(has(character, "FirstPerson = Frame.mode == sc::CameraMode::FirstPersonBodycam"));
    CHECK(has(character, "PresentWeapon(Slice,DeltaSeconds,FirstPerson)") && has(character, "Piece->SetVisibility(FirstPerson)"));
    // No combat outcome in the camera or its core interface, whichever mode is active (D-008).
    for (const auto& text : {header, camera, code(repo / "core/survival_core/include/survival_core/bodycam.hpp")})
        CHECK(!forbidden_marker(text) && !has(text, "Impact") && !has(text, "Projectile") && !has(text, "strike"));
}

void test_authority_boundary() { // D-002
    for (const auto& path : sources()) {
        const auto text = code(path);
        const auto name = path.filename().string();
        if (name != "SurvivalSimulationSubsystem.cpp") {
            CHECK(!has(text, "survival_persistence") && !has(text, "std::filesystem"));
            CHECK(!has(text, "SessionSnapshot") && !has(text, "->advance("));
        }
        CHECK(!has(text, "const_cast") && !has(text, "InventoryWorld") && !has(text, "USaveGame"));
    }
    const auto host = code(module / "Private/SurvivalSimulationSubsystem.cpp");
    CHECK(has(host, "survival_persistence::save(") && has(host, "survival_persistence::load("));
    CHECK(has(host, "InWorld.GetNetMode() == NM_Client") && has(host, "Live->coop().receive("));
    CHECK(has(host, "Live->coop().snapshot(") && has(host, "Live->coop().acknowledge("));
    CHECK(has(host, "sc::route_audio(") && has(host, "OnSoundReady.Broadcast(Sound)"));
    CHECK(has(host, "Replica.receive(") && has(host, "GetWorldRef().GetNetMode() != NM_Client"));
    CHECK(has(host, "coop-trial.json") && has(host, "slice.json"));
    CHECK(!has(host, ".full(") && !has(host, "emit("));
    for (const auto& entry : fs::directory_iterator(repo / "core/survival_core/include/survival_core")) {
        const auto text = code(entry.path());
        CHECK(!has(text, "survival_persistence") && !has(text, "<filesystem>") && !has(text, "<fstream>"));
        CHECK(!has(text, "UObject") && !has(text, "CoreMinimal"));
        CHECK(count(text, R"(\b(check|checkf|verify|ensure|unimplemented|TEXT|PI)\s*\()") == 0); // UE macros.
    }
}

void test_build_wiring() {
    const auto build = code(module / "SurvivalGame.Build.cs");
    for (const char* part : {"CppStandardVersion.Cpp20", "bEnableExceptions = true", "\"EnhancedInput\"", "\"InputCore\"",
                             "survival_core.lib", "survival_persistence.lib", "\"survival_persistence\", \"include\""})
        CHECK(has(build, part));
    const auto project = read(repo / "unreal/SurvivalGame.uproject");
    CHECK(has(project, "\"EngineAssociation\": \"5.5\"") && has(project, "\"EnhancedInput\""));
    CHECK(has(read(repo / "unreal/Config/DefaultEngine.ini"),
              "GlobalDefaultGameMode=/Script/SurvivalGame.SurvivalGameMode"));
    // Project includes resolve inside the module or the core libraries.
    const std::regex include(R"re(#include "(Survival\w+\.h|survival_\w+/\w+\.hpp)")re");
    for (const auto& path : sources()) {
        const auto text = read(path);
        for (std::sregex_iterator it(text.begin(), text.end(), include), end; it != end; ++it) {
            const std::string file = (*it)[1];
            CHECK(fs::exists(module / "Public" / file) || fs::exists(repo / "core/survival_core/include" / file) ||
                  fs::exists(repo / "core/survival_persistence/include" / file));
        }
    }
}

// Declared functions need a definition, except those UHT generates.
void test_definitions() {
    std::string bodies;
    for (const auto& path : sources()) if (path.extension() == ".cpp") bodies += code(path);
    const std::regex type(R"(class (?:SURVIVALGAME_API )?([UA]Survival\w+)[^;{]*\{)");
    const std::regex function(R"((\w+)\([^;{}()]*\)\s*(?:const)?\s*(?:override)?\s*;)");
    unsigned checked = 0;
    for (const auto& path : sources()) {
        if (path.extension() != ".h") continue;
        auto text = code(path);
        text = std::regex_replace(text, std::regex(R"(UFUNCTION\(BlueprintImplementableEvent[^)]*\)[^;]*;)"), "");
        for (std::sregex_iterator it(text.begin(), text.end(), type), end; it != end; ++it) {
            const auto start = static_cast<std::size_t>(it->position() + it->length());
            const auto next = text.find("\n};", start);
            const auto body = text.substr(start, next - start);
            for (std::sregex_iterator f(body.begin(), body.end(), function); f != end; ++f) {
                const auto symbol = (*it)[1].str() + "::" + (*f)[1].str() + "(";
                if (!has(bodies, symbol)) std::cerr << "missing definition: " << symbol << '\n';
                CHECK(has(bodies, symbol));
                ++checked;
            }
        }
    }
    CHECK(checked >= 40);
}
} // namespace

int main() {
    test_reflection_macros();
    test_required_types();
    test_no_combat_markers();
    test_combat_bridge();
    test_unified_inventory();
    test_shared_input();
    test_perspective_toggle();
    test_authority_boundary();
    test_build_wiring();
    test_definitions();
}
