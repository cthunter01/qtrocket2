// The SVG parts export of a design window (main/SvgExport, OpenRocket's
// BasicFrame.exportSvgProfilesAction(components), which no JUnit test covers): the name proposed
// for the file as a table, the options question, and every way out of the flow with what it leaves
// in the preferences and on the disk: Cancel of the options, nothing to draw, Cancel of the file
// question, No at the overwrite question, a file that cannot be written and the sheet written; a
// design that changes and a window that closes during a question. Three OpenRocket bugs are fixed
// in the flow, each pinned here where its marker stands.

#include "QtRocket/gui/main/SvgExport.h"

#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "tree/ProbeDesign.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ProbeDesign;
using Gui::Test::ScriptedUserPrompts;
using Kinds      = std::vector<std::string_view>;
using Names      = std::initializer_list<std::string_view>;
using NameSource = SvgExport::NameSource;

/// The kinds of @p prompts' questions and messages, in order, by name.
[[nodiscard]] Kinds promptKinds(const ScriptedUserPrompts& prompts)
{
    Kinds kinds;
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// The ids of the components of @p rocket named @p names, in their order.
[[nodiscard]] std::vector<Uuid> idsOf(Rocket& rocket, Names names)
{
    std::vector<Uuid> ids;
    for (const std::string_view name : names)
    {
        ids.push_back(ProbeDesign::find(rocket, name).getId());
    }
    return ids;
}

/// Options that differ from the stored defaults in each of the eight values.
[[nodiscard]] SvgExportOptions chosenOptions()
{
    return {Color(10, 20, 30), 0.35, true, Color(40, 50, 60), 3.5, false, Color(70, 80, 90), 0.025};
}

/// The names of the values in which @p left and @p right differ.
[[nodiscard]] std::vector<std::string> differingValues(const SvgExportOptions& left,
                                                       const SvgExportOptions& right)
{
    std::vector<std::string> names;
    const auto               add = [&names](bool differs, std::string_view name) {
        if (differs)
        {
            names.emplace_back(name);
        }
    };
    add(left.getStrokeColor() != right.getStrokeColor(), "strokeColor");
    add(left.getStrokeWidthMm() != right.getStrokeWidthMm(), "strokeWidth");
    add(left.isDrawCrosshair() != right.isDrawCrosshair(), "drawCrosshair");
    add(left.getCrosshairColor() != right.getCrosshairColor(), "crosshairColor");
    add(left.getCrosshairSizeMm() != right.getCrosshairSizeMm(), "crosshairSize");
    add(left.isShowLabels() != right.isShowLabels(), "showLabels");
    add(left.getLabelColor() != right.getLabelColor(), "labelColor");
    add(left.getPartSpacingM() != right.getPartSpacingM(), "partSpacing");
    return names;
}

/// The text of @p file; an empty text, with a test failure, when it cannot be read.
[[nodiscard]] std::string textOfFile(const std::filesystem::path& file)
{
    const Result<std::string> text = readTextFile(file);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

/// The sheet the core draws of the components @p ids of @p rocket with @p options; an empty text,
/// with a test failure, when it draws none.
[[nodiscard]] std::string sheetOf(const Rocket& rocket, const std::vector<Uuid>& ids,
                                  const SvgExportOptions& options)
{
    const Result<std::string> text = SvgRocketPartsExporter::exportText(rocket, ids, options);
    if (!text.has_value())
    {
        ADD_FAILURE() << text.error().message;
        return {};
    }
    return *text;
}

/// SvgExport::proposedFileName() for the probes' design (ProbeDesign, with its empty stage
/// "Booster") whose rocket is named @p rocketName: of the entry's components @p components, the
/// first of which is renamed @p renamed when that is given, in a chooser in the system's
/// temporary directory.
[[nodiscard]] std::string proposedName(NameSource source, Names components,
                                       std::string_view                rocketName = "Probe",
                                       std::optional<std::string_view> renamed    = std::nullopt)
{
    const ProbeDesign design(ProbeDesign::Booster::EMPTY);
    design.rocket().setName(rocketName);
    const std::vector<Uuid> ids = idsOf(design.rocket(), components);
    if (renamed.has_value() && !ids.empty())
    {
        design.rocket().findComponent(ids.front())->setName(*renamed);
    }
    return QtStrings::toUtf8(SvgExport::proposedFileName(design.rocket(), ids, source,
                                                         std::filesystem::temp_directory_path()));
}

/// Prompts that do something of the test's before the next question of one kind, a question that
/// runs an event loop in which a window may close and a design change, then ask it as the script
/// says.
class ActingPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    /// The question before which the test acts.
    enum class Before
    {
        OPTIONS,
        FILE,
        OVERWRITE,
    };

    ActingPrompts(UserPrompts& delegate, Before before, std::function<void()> act)
      : ForwardingUserPrompts(delegate), m_before(before), m_act(std::move(act))
    {
    }

    [[nodiscard]] std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* parent, const SvgExportOptionsRequest& request) override
    {
        act(Before::OPTIONS);
        return delegate().askSvgExportOptions(parent, request);
    }

    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget*               parent,
                                                            const SaveFileRequest& request) override
    {
        act(Before::FILE);
        return delegate().askSaveFile(parent, request);
    }

    [[nodiscard]] bool askOverwrite(QWidget* parent, const QString& fileName) override
    {
        act(Before::OVERWRITE);
        return delegate().askOverwrite(parent, fileName);
    }

private:
    void act(Before question)
    {
        if (question == m_before && m_act)
        {
            std::exchange(m_act, {})();
        }
    }

    Before                m_before;
    std::function<void()> m_act;
};

/// A window of a window manager on the probes' design with an empty second stage (ProbeDesign:
/// the stage "Sustainer" with NC, BT1 holding IT with EB, CR1 and Fins, and BT2 holding Chute;
/// the stage "Booster", which draws nothing), over test services whose prompts the test scripts,
/// and a directory for the files.
class SvgExportTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// Opens the window.
    [[nodiscard]] MainWindow& open()
    {
        return m_manager->addDocument(ProbeDesign::makeDocument(ProbeDesign::Booster::EMPTY));
    }

    /// The ids of the components of @p window's design named @p names.
    [[nodiscard]] static std::vector<Uuid> ids(MainWindow& window, Names names)
    {
        return idsOf(window.document().getRocket(), names);
    }

    /// The export of @p window as the popup's entry asks for it with @p selection selected:
    /// SvgExport::exportParts() through @p prompts, or the services' own.
    void exportParts(MainWindow& window, const std::vector<Uuid>& selection,
                     UserPrompts* prompts = nullptr)
    {
        const GuiServices& own = m_services.services();
        SvgExport::exportParts(window, prompts != nullptr ? own.withPrompts(*prompts) : own,
                               selection, NameSource::COMPONENTS);
    }

    /// Scripts the options dialog's OK with chosenOptions() and the components @p names of
    /// @p window's design.
    void chooseComponents(MainWindow& window, Names names)
    {
        prompts().answerSvgExportOptions(UserPrompts::SvgExportChoice{
            .options = chosenOptions(), .componentIds = ids(window, names)});
    }

    /// Scripts the file dialog's answer: @p file, in its directory.
    void chooseFile(const std::filesystem::path& file)
    {
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = file.parent_path(), .saveSimulationData = std::nullopt});
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted (MainWindow::isClosed()).
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// The eight SVG preferences as they are stored now.
    [[nodiscard]] SvgExportOptions storedOptions()
    {
        return SvgExport::storedOptions(m_services.preferences());
    }

    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] InMemoryPreferences& preferences() noexcept { return m_services.preferences(); }
    [[nodiscard]] const GuiServices&   services() const noexcept { return m_services.services(); }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    Gui::Test::TestGuiServices     m_services;
    QtRocket::Test::TempDir        m_directory;
    std::unique_ptr<WindowManager> m_manager{std::make_unique<WindowManager>(
        m_services.services(), WindowManager::LastWindowBehaviour::EXIT)};
};

using SvgExportNames = Gui::Test::GuiTest;

// ---------------------------------------------------------------------------- the proposed name

TEST_F(SvgExportNames, TheFileMenusEntryProposesTheRocketsName)
{
    // BasicFrame.java:2067-2074, Java's components == null: the rocket's name whatever is
    // selected.
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}), "Probe");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {"BT1"}), "Probe");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {"BT1", "Fins"}), "Probe");
    // The name as it is, not trimmed.
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, " My rocket "), " My rocket ");
}

TEST_F(SvgExportNames, TheComponentsEntryProposesTheOneComponentsNameOrComponents)
{
    // BasicFrame.java:2060-2066: one component's name; "components" for several.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}), "BT1");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Booster"}), "Booster");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Chute"}), "Chute");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1", "Fins"}), "components");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"NC", "BT1", "BT2"}), "components");
}

TEST_F(SvgExportNames, ABlankNameGivesWayToJavasFallback)
{
    // "rocket" for a rocket's blank name, the component's kind (getComponentName()) for a
    // component's (String.isBlank()). A name of ASCII white space is never stored
    // (RocketComponent::setName() puts the kind's name in its place, as Java's), so only a name
    // of other white space meets the fallbacks: em spaces (U+2003), which the regex of setName()
    // does not know and String.isBlank() does.
    const std::string emSpace = "\xE2\x80\x83";
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, " \t "), "Rocket");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, emSpace), "rocket");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {"BT1"}, emSpace + " " + emSpace), "rocket");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", ""), "Body Tube");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", emSpace), "Body Tube");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Fins"}, "Probe", emSpace + emSpace),
              "Trapezoidal Fin Set");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"NC"}, "Probe", " " + emSpace), "Nose Cone");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Booster"}, "Probe", emSpace), "Stage");
    // Several, the first with a blank name: still "components".
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1", "Fins"}, "Probe", emSpace),
              "components");
    // A no-break space is no white space of Java's: the name stays.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", "\xC2\xA0"), "\xC2\xA0");
}

TEST_F(SvgExportNames, TheComponentsEntryWithoutAComponentProposesTheRocketsName)
{
    // components != null && !components.isEmpty() is false: the rocket's name, as the File menu's.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {}), "Probe");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {}, "\xE2\x80\x83"), "rocket");
}

TEST_F(SvgExportNames, AComponentThatWentIsLeftOut)
{
    // QtRocket's: the entry's components are ids, and the file is asked for after the options
    // dialog, when a component may have gone.
    const ProbeDesign design(ProbeDesign::Booster::EMPTY);
    design.rocket().setName("Probe");
    const std::filesystem::path directory = std::filesystem::temp_directory_path();
    const Uuid                  gone;
    const Uuid                  tube = design.find("BT1").getId();
    const Uuid                  fins = design.find("Fins").getId();
    const auto                  name = [&design, &directory](const std::vector<Uuid>& ids) {
        return QtStrings::toUtf8(
            SvgExport::proposedFileName(design.rocket(), ids, NameSource::COMPONENTS, directory));
    };
    EXPECT_EQ(name({gone}), "Probe");
    EXPECT_EQ(name({gone, tube}), "BT1");
    EXPECT_EQ(name({tube, gone, fins}), "components");
}

TEST_F(SvgExportNames, ANameNoSaveChooserProposesGivesWayToItsFallback)
{
    // OpenRocket bug (to be numbered): The proposed SVG file name is the component's or rocket's
    // name as it is (BasicFrame.java:2057-2086 proposes new File(directory, name +
    // "-profile.svg") whatever the name holds). A name with a path separator, or with another of
    // the characters / \ : * ? " < > | that no save chooser proposes, gives way to the fallback
    // Java has for a blank name.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Fins"}, "Probe", "Fins 1/4"),
              "Trapezoidal Fin Set");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"Fins"}, "Probe", "/Fins"),
              "Trapezoidal Fin Set");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", "..\\BT1"), "Body Tube");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", "Tube: fore"), "Body Tube");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"NC"}, "Probe", "Cone?"), "Nose Cone");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, "Probe 1/2"), "rocket");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, "/Probe"), "rocket");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, "Probe <2>"), "rocket");
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {}, "A|B"), "rocket");
    // Several components are "components" whatever their names are.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1", "Fins"}, "Probe", "a/b"), "components");
    // What a chooser proposes stays: dots, spaces and the characters of other languages.
    EXPECT_EQ(proposedName(NameSource::COMPONENTS, {"BT1"}, "Probe", "Tube 1.5 (fore)"),
              "Tube 1.5 (fore)");
    EXPECT_EQ(proposedName(NameSource::ROCKET, {}, "R\xC3\xA4kete"), "R\xC3\xA4kete");
}

TEST_F(SvgExportNames, TheSuffixIsTheComponentsTabs)
{
    EXPECT_EQ(SvgExport::fileSuffix(), QStringLiteral("-profile.svg"));
}

// ------------------------------------------------------------------------------ the preferences

TEST_F(SvgExportTest, TheStoredOptionsAreTheEightSvgPreferences)
{
    // The defaults of the preferences (ApplicationPreferences' SVG getters), and chosenOptions(),
    // which differs from them in every value, stored and read back.
    const SvgExportOptions defaults = storedOptions();
    EXPECT_EQ(defaults.getStrokeColor(), preferences().getSvgStrokeColor());
    EXPECT_EQ(defaults.getStrokeWidthMm(), 0.1);
    EXPECT_FALSE(defaults.isDrawCrosshair());
    EXPECT_EQ(defaults.getCrosshairColor(), preferences().getSvgCrosshairColor());
    EXPECT_EQ(defaults.getCrosshairSizeMm(), 2.0);
    EXPECT_TRUE(defaults.isShowLabels());
    EXPECT_EQ(defaults.getLabelColor(), preferences().getSvgLabelColor());
    EXPECT_EQ(defaults.getPartSpacingM(), 0.01);
    EXPECT_EQ(differingValues(defaults, chosenOptions()).size(), 8U);

    SvgExport::storeOptions(preferences(), chosenOptions());
    EXPECT_EQ(storedOptions(), chosenOptions());
    EXPECT_EQ(preferences().getSvgStrokeColor(), Color(10, 20, 30));
    EXPECT_EQ(preferences().getSvgStrokeWidth(), 0.35);
    EXPECT_TRUE(preferences().isSvgDrawCrosshair());
    EXPECT_EQ(preferences().getSvgCrosshairColor(), Color(40, 50, 60));
    EXPECT_EQ(preferences().getSvgCrosshairSize(), 3.5);
    EXPECT_FALSE(preferences().isSvgShowLabels());
    EXPECT_EQ(preferences().getSvgLabelColor(), Color(70, 80, 90));
    EXPECT_EQ(preferences().getSvgPartSpacing(), 0.025);
}

// -------------------------------------------------------------------------- the options question

TEST_F(SvgExportTest, AsksTheOptionsOverTheComponentsTheExportOffersWithTheStoredOptions)
{
    // new SvgOptionsDialog(frame, document, initiallySelected) and setFromPreferences(prefs): the
    // components the export offers, the entry's components selected (a parachute among them,
    // which the dialog does not offer and leaves out), the stored options in the fields.
    MainWindow& window = open();
    SvgExport::storeOptions(preferences(), chosenOptions());
    const std::vector<Uuid> selection = ids(window, {"BT1", "Chute", "Fins"});
    prompts().answerSvgExportOptions(std::nullopt);
    exportParts(window, selection);

    ASSERT_EQ(prompts().svgExportOptionsQuestions().size(), 1U);
    const ScriptedUserPrompts::SvgExportOptionsQuestion& question =
        prompts().svgExportOptionsQuestions().front();
    EXPECT_EQ(question.offered,
              SvgRocketPartsExporter::collectExportableComponents(window.document().getRocket()));
    // The rocket, the two stages, NC, BT1, IT, EB, CR1, Fins and BT2: not the parachute.
    EXPECT_EQ(question.offered.size(), 10U);
    EXPECT_EQ(question.initialSelection, selection);
    EXPECT_EQ(question.options, chosenOptions());
    EXPECT_EQ(question.document, &window.document());
    EXPECT_EQ(question.preferences, &preferences());
}

TEST_F(SvgExportTest, CancelOfTheOptionsStoresNothingAndAsksNoFile)
{
    MainWindow&            window = open();
    const SvgExportOptions before = storedOptions();
    prompts().answerSvgExportOptions(std::nullopt);
    exportParts(window, ids(window, {"BT1"}));
    EXPECT_EQ(promptKinds(prompts()), Kinds{"SVG_EXPORT_OPTIONS"});
    EXPECT_EQ(storedOptions(), before);
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
}

TEST_F(SvgExportTest, TheEightOptionsAreStoredOnceTheDialogIsAcceptedWhateverTheFileQuestionGives)
{
    // OpenRocket bug (to be numbered): The SVG options are stored in two halves
    // (SVGOptionPanel.java:271-277 stores the part spacing and the crosshair size at OK,
    // BasicFrame.java:2100-2106 the other six only after the file and overwrite questions): OK,
    // then Cancel of the file question, leaves all eight stored.
    MainWindow& window = open();
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, ids(window, {"BT1"}));
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    EXPECT_EQ(storedOptions(), chosenOptions());
    EXPECT_TRUE(differingValues(storedOptions(), chosenOptions()).empty());
    // Cancel of the file question stores no directory.
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
}

// ------------------------------------------------------------------------------- nothing to draw

TEST_F(SvgExportTest, AnExportOfNothingIsToldBeforeAnyFileIsAskedFor)
{
    // OpenRocket bug (to be numbered): An SVG export of nothing is refused only after the file
    // was chosen and its overwrite confirmed (BasicFrame.java:2108-2130: the exporter's
    // IllegalStateException). Only an empty stage chosen: the message, and no file question.
    MainWindow& window = open();
    preferences().setDefaultDirectory(directory().path());
    chooseComponents(window, {"Booster"});
    exportParts(window, ids(window, {"Booster"}));
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "MESSAGE"}));
    const ScriptedUserPrompts::Prompt& message = prompts().prompts().back();
    EXPECT_EQ(message.title, QStringLiteral("SVG Profiles"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("INFORMATION"),
                           QStringLiteral("This design does not contain components to export.")}));
    EXPECT_TRUE(prompts().saveFileRequests().empty());
    // The options were chosen with OK: they are stored.
    EXPECT_EQ(storedOptions(), chosenOptions());
    EXPECT_TRUE(std::filesystem::is_empty(directory().path()));
}

TEST_F(SvgExportTest, AStageWithAPartBelowItIsExported)
{
    // The other stage, chosen alone, brings the parts of its subtree: no message.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("stage.svg");
    chooseComponents(window, {"Sustainer"});
    chooseFile(file);
    exportParts(window, ids(window, {"Sustainer"}));
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    EXPECT_EQ(textOfFile(file),
              sheetOf(window.document().getRocket(), ids(window, {"Sustainer"}), chosenOptions()));
}

// ----------------------------------------------------------------------------- the file question

TEST_F(SvgExportTest, TheFileQuestionIsAPlainSaveChoosersInTheDefaultDirectory)
{
    // A JFileChooser (no SaveFileChooser: no title of its own, no refusal of illegal names) with
    // FileHelper.SVG_FILTER chosen beside the accept-all filter, in the default directory, the
    // name with "-profile.svg" proposed.
    MainWindow& window = open();
    preferences().setDefaultDirectory(directory().path());
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, ids(window, {"BT1"}));
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = prompts().saveFileRequests().front();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters,
              (QStringList{QStringLiteral("SVG files (*.svg)"), FileNames::allFilesFilter()}));
    EXPECT_EQ(request.directory, directory().path());
    EXPECT_EQ(request.fileName, QStringLiteral("BT1-profile.svg"));
    EXPECT_FALSE(request.refuseIllegalNames);
    EXPECT_FALSE(request.saveSimulationData.has_value());
    EXPECT_FALSE(request.csvOptions.has_value());
    // Cancel: nothing written, the default directory as it was.
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    EXPECT_TRUE(std::filesystem::is_empty(directory().path()));
    EXPECT_EQ(preferences().getDefaultDirectory(), directory().path());
}

TEST_F(SvgExportTest, WithoutADefaultDirectoryTheFileDialogChoosesItsOwn)
{
    MainWindow& window = open();
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, ids(window, {"BT1"}));
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_TRUE(prompts().saveFileRequests().front().directory.empty());
}

TEST_F(SvgExportTest, TheNameProposedIsTheEntrysNeverTheDialogsChoice)
{
    // BasicFrame.java:2057-2075 reads the action's parameter, the components the entry was
    // triggered with: one component triggered and three chosen in the dialog is still that
    // component's name; the File menu's entry proposes the rocket's.
    MainWindow& window = open();
    window.document().getRocket().setName("Probe");
    chooseComponents(window, {"NC", "Fins", "BT2"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, ids(window, {"BT1"}));
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, ids(window, {"NC", "Fins", "BT2"}));
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    SvgExport::exportParts(window, services(), ids(window, {"BT1"}), NameSource::ROCKET);
    ASSERT_EQ(prompts().saveFileRequests().size(), 3U);
    EXPECT_EQ(prompts().saveFileRequests()[0].fileName, QStringLiteral("BT1-profile.svg"));
    EXPECT_EQ(prompts().saveFileRequests()[1].fileName, QStringLiteral("components-profile.svg"));
    EXPECT_EQ(prompts().saveFileRequests()[2].fileName, QStringLiteral("Probe-profile.svg"));
}

TEST_F(SvgExportTest, AnUnproposableNameIsNotProposedToTheFileDialog)
{
    // OpenRocket bug (to be numbered): The proposed SVG file name is the component's or rocket's
    // name as it is. A component named with a path separator: its kind is proposed.
    MainWindow& window = open();
    preferences().setDefaultDirectory(directory().path());
    const std::vector<Uuid> fins = ids(window, {"Fins"});
    window.document().getRocket().findComponent(fins.front())->setName("Fins 1/4");
    chooseComponents(window, {"BT1"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, fins);
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(prompts().saveFileRequests().front().fileName,
              QStringLiteral("Trapezoidal Fin Set-profile.svg"));
}

// -------------------------------------------------------------------------------- the file written

TEST_F(SvgExportTest, WritesTheSheetOfTheComponentsAndOptionsChosen)
{
    // The components chosen in the dialog, never the entry's, with the options chosen; the
    // extension forced (FileHelper.forceExtension()); the dialog's directory stored.
    MainWindow&                 window = open();
    const std::filesystem::path folder = directory().resolve("sheets");
    std::filesystem::create_directories(folder);
    chooseComponents(window, {"NC", "Fins", "BT2"});
    chooseFile(folder / "parts");
    exportParts(window, ids(window, {"BT1"}));

    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    EXPECT_FALSE(std::filesystem::exists(folder / "parts"));
    const std::string sheet =
        sheetOf(window.document().getRocket(), ids(window, {"NC", "Fins", "BT2"}), chosenOptions());
    EXPECT_FALSE(sheet.empty());
    EXPECT_EQ(textOfFile(folder / "parts.svg"), sheet);
    EXPECT_NE(sheet, sheetOf(window.document().getRocket(), ids(window, {"BT1"}), chosenOptions()));
    EXPECT_NE(sheet, sheetOf(window.document().getRocket(), ids(window, {"NC", "Fins", "BT2"}),
                             SvgExport::storedOptions(InMemoryPreferences())));
    EXPECT_EQ(preferences().getDefaultDirectory(), folder);
    EXPECT_EQ(storedOptions(), chosenOptions());
}

TEST_F(SvgExportTest, AFileWithTheExtensionKeepsItsName)
{
    MainWindow& window = open();
    chooseComponents(window, {"BT1"});
    chooseFile(directory().resolve("Tube.SVG"));
    exportParts(window, ids(window, {"BT1"}));
    EXPECT_EQ(textOfFile(directory().resolve("Tube.SVG")),
              sheetOf(window.document().getRocket(), ids(window, {"BT1"}), chosenOptions()));
    EXPECT_FALSE(std::filesystem::exists(directory().resolve("Tube.SVG.svg")));
}

TEST_F(SvgExportTest, NoAtTheOverwriteQuestionWritesNothingAndStoresNoDirectory)
{
    // FileHelper.confirmWrite() of the file with its extension forced; the directory is stored
    // only after it (BasicFrame.java:2092-2097).
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("parts.svg", "the old sheet");
    chooseComponents(window, {"BT1"});
    chooseFile(directory().resolve("parts"));
    prompts().answerOverwrite(false);
    exportParts(window, ids(window, {"BT1"}));
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(prompts().prompts().back().texts, QStringList{QStringLiteral("parts.svg")});
    EXPECT_EQ(textOfFile(file), "the old sheet");
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
    EXPECT_EQ(storedOptions(), chosenOptions());
}

TEST_F(SvgExportTest, YesAtTheOverwriteQuestionReplacesTheFile)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("parts.svg", "the old sheet");
    chooseComponents(window, {"BT1", "Fins"});
    chooseFile(file);
    prompts().answerOverwrite(true);
    exportParts(window, ids(window, {"BT1"}));
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(textOfFile(file), sheetOf(window.document().getRocket(), ids(window, {"BT1", "Fins"}),
                                        chosenOptions()));
    EXPECT_EQ(preferences().getDefaultDirectory(), directory().path());
}

TEST_F(SvgExportTest, AFileThatCannotBeWrittenIsAnError)
{
    // A file of a directory that does not exist: the core's error in OpenRocket's sentence
    // (main.menu.file.exportAs.SVGProfiles.error, whose %s is the exception's message in Java).
    // The directory was stored before the export, as Java stores it (BasicFrame.java:2097).
    MainWindow&                 window = open();
    const std::filesystem::path folder = directory().resolve("missing");
    const std::filesystem::path file   = folder / "parts.svg";
    chooseComponents(window, {"BT1"});
    chooseFile(file);
    exportParts(window, ids(window, {"BT1"}));

    const Result<void> failure = SvgRocketPartsExporter::exportTo(
        window.document().getRocket(), ids(window, {"BT1"}), file, chosenOptions());
    ASSERT_FALSE(failure.has_value());
    EXPECT_EQ(failure.error().code, ErrorCode::IO);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE", "MESSAGE"}));
    const ScriptedUserPrompts::Prompt& message = prompts().prompts().back();
    EXPECT_EQ(message.title, QStringLiteral("SVG Profiles"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("ERROR"),
                                          QStringLiteral("Could not export SVG profiles: ") +
                                              QtStrings::fromUtf8(failure.error().message) +
                                              QStringLiteral(".")}));
    EXPECT_FALSE(failure.error().message.empty());
    EXPECT_FALSE(std::filesystem::exists(folder));
    EXPECT_EQ(preferences().getDefaultDirectory(), folder);
    EXPECT_EQ(storedOptions(), chosenOptions());
}

TEST_F(SvgExportTest, TheMessagesAreOpenRockets)
{
    const UserPrompts::Message nothing = SvgExport::nothingToExportMessage();
    EXPECT_EQ(nothing.severity, UserPrompts::Severity::INFORMATION);
    EXPECT_EQ(nothing.title, QStringLiteral("SVG Profiles"));
    EXPECT_EQ(nothing.lines,
              QStringList{QStringLiteral("This design does not contain components to export.")});
    const UserPrompts::Message failed = SvgExport::exportFailedMessage(QStringLiteral("no space"));
    EXPECT_EQ(failed.severity, UserPrompts::Severity::ERROR);
    EXPECT_EQ(failed.title, QStringLiteral("SVG Profiles"));
    EXPECT_EQ(failed.lines,
              QStringList{QStringLiteral("Could not export SVG profiles: no space.")});
}

// ------------------------------------------------------------- a design that changes meanwhile

TEST_F(SvgExportTest, AComponentRemovedDuringTheFileQuestionLeavesNothingToExport)
{
    // The components are ids, looked up again after each question: the one chosen went while
    // the file dialog was open, so the export finds no part (ErrorCode::NOT_FOUND, Java's
    // IllegalStateException) and says so; no file is written.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("fins.svg");
    const std::vector<Uuid>     fins   = ids(window, {"Fins"});
    ActingPrompts               acting(prompts(), ActingPrompts::Before::FILE, [&window, &fins] {
        Rocket&          rocket = window.document().getRocket();
        RocketComponent& tube   = ProbeDesign::find(rocket, "BT1");
        static_cast<void>(tube.removeChild(rocket.findComponent(fins.front())));
    });
    chooseComponents(window, {"Fins"});
    chooseFile(file);
    exportParts(window, fins, &acting);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE", "MESSAGE"}));
    EXPECT_EQ(prompts().prompts().back().texts,
              (QStringList{QStringLiteral("INFORMATION"),
                           QStringLiteral("This design does not contain components to export.")}));
    EXPECT_FALSE(std::filesystem::exists(file));
    // The name was proposed while the component was there.
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(prompts().saveFileRequests().front().fileName, QStringLiteral("Fins-profile.svg"));
}

TEST_F(SvgExportTest, AnEntrysComponentRemovedDuringTheOptionsIsNotNamed)
{
    // The entry's one component went while the options dialog was open: the rocket's name is
    // proposed, and the components chosen in the dialog are exported.
    MainWindow&             window = open();
    const std::vector<Uuid> fins   = ids(window, {"Fins"});
    window.document().getRocket().setName("Probe");
    ActingPrompts acting(prompts(), ActingPrompts::Before::OPTIONS, [&window, &fins] {
        Rocket&          rocket = window.document().getRocket();
        RocketComponent& tube   = ProbeDesign::find(rocket, "BT1");
        static_cast<void>(tube.removeChild(rocket.findComponent(fins.front())));
    });
    chooseComponents(window, {"NC"});
    prompts().answerSaveFile(std::nullopt);
    exportParts(window, fins, &acting);
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(prompts().saveFileRequests().front().fileName, QStringLiteral("Probe-profile.svg"));
}

// --------------------------------------------------------------- a window that closes meanwhile

TEST_F(SvgExportTest, AClosedWindowAsksNothing)
{
    MainWindow&             window    = open();
    const std::vector<Uuid> selection = ids(window, {"BT1"});
    close(window);
    exportParts(window, selection);
    EXPECT_TRUE(window.isClosed());
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(SvgExportTest, AWindowClosedDuringTheOptionsStoresNothingAndAsksNoMore)
{
    MainWindow&            window = open();
    const SvgExportOptions before = storedOptions();
    ActingPrompts          acting(prompts(), ActingPrompts::Before::OPTIONS,
                                  [this, &window] { close(window); });
    chooseComponents(window, {"BT1"});
    exportParts(window, ids(window, {"BT1"}), &acting);
    EXPECT_TRUE(window.isClosed());
    EXPECT_EQ(promptKinds(prompts()), Kinds{"SVG_EXPORT_OPTIONS"});
    EXPECT_EQ(storedOptions(), before);
}

TEST_F(SvgExportTest, AWindowThatWentDuringTheOptionsAsksNoMore)
{
    // Closed and deleted while the options dialog was open.
    MainWindow&            window = open();
    const SvgExportOptions before = storedOptions();
    ActingPrompts          acting(prompts(), ActingPrompts::Before::OPTIONS, [this, &window] {
        close(window);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    });
    chooseComponents(window, {"BT1"});
    exportParts(window, ids(window, {"BT1"}), &acting);
    EXPECT_EQ(promptKinds(prompts()), Kinds{"SVG_EXPORT_OPTIONS"});
    EXPECT_EQ(storedOptions(), before);
}

TEST_F(SvgExportTest, AWindowClosedDuringTheFileQuestionWritesNothing)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("parts.svg");
    ActingPrompts               acting(prompts(), ActingPrompts::Before::FILE,
                                       [this, &window] { close(window); });
    chooseComponents(window, {"BT1"});
    chooseFile(file);
    exportParts(window, ids(window, {"BT1"}), &acting);
    EXPECT_TRUE(window.isClosed());
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"}));
    EXPECT_FALSE(std::filesystem::exists(file));
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
}

TEST_F(SvgExportTest, AWindowClosedDuringTheOverwriteQuestionWritesNothing)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("parts.svg", "the old sheet");
    ActingPrompts               acting(prompts(), ActingPrompts::Before::OVERWRITE,
                                       [this, &window] { close(window); });
    chooseComponents(window, {"BT1"});
    chooseFile(file);
    prompts().answerOverwrite(true);
    exportParts(window, ids(window, {"BT1"}), &acting);
    EXPECT_TRUE(window.isClosed());
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(textOfFile(file), "the old sheet");
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
