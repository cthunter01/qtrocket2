// File > Export as > RockSim of a design window (main/RockSimExport, OpenRocket's
// BasicFrame.exportRockSimAction(), which no JUnit test covers): the file question, and every way
// out of the flow with what it leaves in the preferences, on the disk and in the design: Cancel
// of the file question, No at the overwrite question, Cancel and closing of the format's warning,
// a file that cannot be written, and the design written; an edit still being typed in the
// configuration dialog; a window that closes during a question. Three OpenRocket bugs are fixed
// in the flow, 222, 223 and 224, each pinned here where a test names it. What a RockSim file of a
// design holds is the core's (RockSimExportGolden).

#include "QtRocket/gui/main/RockSimExport.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QEvent>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "tree/ProbeDesign.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ProbeDesign;
using Gui::Test::ScriptedUserPrompts;
using Kinds = std::vector<std::string_view>;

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

/// Prompts that do something of the test's before the next question of one kind, a question that
/// runs an event loop in which a window may close, then ask it as the script says.
class ActingPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    /// The question before which the test acts.
    enum class Before
    {
        FILE,
        OVERWRITE,
        FORMAT_WARNING,
    };

    ActingPrompts(UserPrompts& delegate, Before before, std::function<void()> act)
      : ForwardingUserPrompts(delegate), m_before(before), m_act(std::move(act))
    {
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

    [[nodiscard]] RockSimExportAnswer askRockSimExport(QWidget* parent) override
    {
        act(Before::FORMAT_WARNING);
        return delegate().askRockSimExport(parent);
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

/// Prompts whose warning of the RockSim format is the application's own dialog
/// (WidgetUserPrompts), every other question the script's.
class RealFormatWarning final : public Gui::Test::ForwardingUserPrompts
{
public:
    explicit RealFormatWarning(UserPrompts& delegate) : ForwardingUserPrompts(delegate) { }

    [[nodiscard]] RockSimExportAnswer askRockSimExport(QWidget* parent) override
    {
        return m_widgets.askRockSimExport(parent);
    }

private:
    WidgetUserPrompts m_widgets;
};

/// How a user leaves the warning of the RockSim format without OK.
enum class Leaves
{
    CANCEL,        ///< the button Cancel
    CLOSE_BUTTON,  ///< the title bar's close button
};

/// Ticks the box of the warning of the RockSim format and leaves it as @p by says.
struct LeaveWarning
{
    Leaves by;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<OptionDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        auto* const box = dialog->findChild<QCheckBox*>();
        ASSERT_NE(box, nullptr);
        box->click();
        if (by == Leaves::CANCEL)
        {
            dialog->buttonBox()->button(QDialogButtonBox::Cancel)->click();
        }
        else
        {
            EXPECT_TRUE(dialog->close());
        }
    }
};

/// A window of a window manager on the probes' design with one stage (ProbeDesign: the stage
/// "Sustainer" with NC, BT1 holding IT with EB, CR1 and Fins, and BT2 holding Chute), over test
/// services whose prompts the test scripts, and a directory for the files. The fixture of the
/// tests that open the configuration dialog (ConfigDialogTest), as one of these does.
class RockSimExportTest : public Gui::Test::ConfigDialogTest
{
protected:
    void SetUp() override
    {
        ConfigDialogTest::SetUp();
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    WindowManager::LastWindowBehaviour::EXIT);
    }

    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        ConfigDialogTest::TearDown();
    }

    /// Opens the window; its design is of the file @p file when one is given.
    [[nodiscard]] MainWindow& open(const std::filesystem::path& file = {})
    {
        std::unique_ptr<OpenRocketDocument> document =
            ProbeDesign::makeDocument(ProbeDesign::Booster::NONE);
        if (!file.empty())
        {
            document->setFile(file);
        }
        return m_manager->addDocument(std::move(document));
    }

    /// The export of @p window through @p prompts, or the services' own.
    void exportDesign(MainWindow& window, UserPrompts* prompts = nullptr)
    {
        const GuiServices& own = m_services.services();
        RockSimExport::exportDesign(window, prompts != nullptr ? own.withPrompts(*prompts) : own);
    }

    /// Scripts the file dialog's answer: @p file, in the directory of the test (or @p chooser).
    void chooseFile(const std::filesystem::path&                file,
                    const std::optional<std::filesystem::path>& chooser = std::nullopt)
    {
        prompts().answerSaveFile(
            UserPrompts::SaveFileAnswer{.file               = file,
                                        .directory          = chooser.value_or(m_directory.path()),
                                        .saveSimulationData = std::nullopt});
    }

    /// The RockSim text of @p document as the core saves it now, through a file of its own that
    /// is gone afterwards; an empty text, with a test failure, when it cannot be saved.
    [[nodiscard]] std::string rockSimTextOf(OpenRocketDocument& document)
    {
        const std::filesystem::path file = m_directory.resolve("expected.rkt");
        StorageOptions              options;
        options.setFileType(StorageOptions::FileType::ROCKSIM);
        GeneralRocketSaver saver(m_services.preferences());
        const Result<void> saved = saver.save(file, document, options);
        if (!saved.has_value())
        {
            ADD_FAILURE() << saved.error().message;
            return {};
        }
        std::string text = textOfFile(file);
        EXPECT_TRUE(std::filesystem::remove(file));
        return text;
    }

    /// Whether the directory of the test holds no file and no directory.
    [[nodiscard]] bool directoryIsEmpty() const
    {
        return std::filesystem::is_empty(m_directory.path());
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted (MainWindow::isClosed()).
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// The one file question asked so far; a test failure and an empty one otherwise.
    [[nodiscard]] UserPrompts::SaveFileRequest theFileQuestion()
    {
        if (prompts().saveFileRequests().size() != 1)
        {
            ADD_FAILURE() << prompts().saveFileRequests().size() << " file questions";
            return {};
        }
        return prompts().saveFileRequests().front();
    }

    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] InMemoryPreferences& preferences() noexcept { return m_services.preferences(); }
    [[nodiscard]] const GuiServices&   services() const noexcept { return m_services.services(); }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    Gui::Test::ConfigDialogServices m_services;
    OpenRocketClipboard             m_clipboard;
    QtRocket::Test::TempDir         m_directory;
    std::unique_ptr<WindowManager>  m_manager;
};

// -------------------------------------------------------------------------- the file question

TEST_F(RockSimExportTest, AsksForTheFileAsASaveChooserOfTheRockSimDesigns)
{
    // DesignFileSaveAsFileChooser.java:65-70 (the type ROCKSIM: the file's name with "rkt", the
    // title, the one filter, no accessory) and BasicFrame.java:1721-1752; Cancel ends it.
    preferences().setDefaultDirectory(directory().path());
    MainWindow& window = open(directory().resolve("rocket.ork"));
    prompts().answerSaveFile(std::nullopt);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    const UserPrompts::SaveFileRequest request = theFileQuestion();
    EXPECT_EQ(request.title, QStringLiteral("Export as RockSim rkt file"));
    EXPECT_EQ(request.nameFilters, QStringList{QStringLiteral("RockSim designs (*.rkt *.rkt.gz)")});
    EXPECT_EQ(request.directory, directory().path());
    EXPECT_EQ(request.fileName, QStringLiteral("rocket.rkt"));
    EXPECT_TRUE(request.refuseIllegalNames);
    EXPECT_FALSE(request.saveSimulationData.has_value());
    EXPECT_FALSE(request.csvOptions.has_value());
    EXPECT_TRUE(directoryIsEmpty());
}

TEST_F(RockSimExportTest, ProposesNoFileForADesignWithoutOne)
{
    preferences().setDefaultDirectory(directory().path());
    MainWindow& window = open();
    prompts().answerSaveFile(std::nullopt);
    exportDesign(window);
    EXPECT_EQ(theFileQuestion().directory, directory().path());
    EXPECT_TRUE(theFileQuestion().fileName.isEmpty());
}

TEST_F(RockSimExportTest, WithoutADefaultDirectoryTheChooserStartsWhereItWants)
{
    MainWindow& window = open();
    prompts().answerSaveFile(std::nullopt);
    exportDesign(window);
    EXPECT_TRUE(theFileQuestion().directory.empty());
    // A cancelled chooser stores no directory.
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
}

// --------------------------------------------------------------------------------- the export

TEST_F(RockSimExportTest, WritesTheDesignAsTheCoreSavesIt)
{
    // saveRockSimFile(): ROCKET_SAVER.save(file, document, options) with new StorageOptions() of
    // the type ROCKSIM.
    MainWindow&       window   = open();
    const std::string expected = rockSimTextOf(window.document());
    chooseFile(directory().resolve("rocket.rkt"));
    prompts().answerRockSimExport(true);
    exportDesign(window);
    // Java's order: the file, then the warning of the format; this design warns of nothing.
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT"}));
    // JAXB_FRAGMENT: no XML declaration.
    EXPECT_TRUE(expected.starts_with("<RockSimDocument>"));
    EXPECT_EQ(textOfFile(directory().resolve("rocket.rkt")), expected);
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(directory().path()));
    // The preference stays on: the box was not ticked.
    EXPECT_TRUE(preferences().getShowRocksimFormatWarning());
    // The wait cursor of the save is gone.
    EXPECT_EQ(QApplication::overrideCursor(), nullptr);
}

/// What an export must leave as it was: the design's file, storage options, unsaved state and
/// undo step, and its window's title.
struct DesignState
{
    std::optional<std::filesystem::path> file;
    StorageOptions                       options;
    bool                                 saved;
    std::optional<std::string>           undo;
    QString                              title;
    bool                                 modified;

    [[nodiscard]] bool operator==(const DesignState&) const = default;
};

[[nodiscard]] DesignState stateOf(const MainWindow& window)
{
    const OpenRocketDocument& document = window.document();
    return {.file     = document.getFile(),
            .options  = window.document().getDefaultStorageOptions(),
            .saved    = document.isSaved(),
            .undo     = document.getUndoDescription(),
            .title    = window.windowTitle(),
            .modified = window.isWindowModified()};
}

TEST_F(RockSimExportTest, TheDesignKeepsItsFileItsOptionsAndItsUnsavedState)
{
    // "Do not update the save state of the document." (BasicFrame.java:1944), nor its storage
    // options: they say what the next Save writes.
    MainWindow&         window   = open(directory().resolve("rocket.ork"));
    OpenRocketDocument& document = window.document();
    document.getDefaultStorageOptions().setExplicitlySet(true);
    document.getDefaultStorageOptions().setSaveSimulationData(true);
    document.addUndoPosition("Rename");
    document.getRocket().setName("Mars");
    preferences().setShowRocksimFormatWarning(false);

    document.setSaved(false);
    const DesignState unsaved = stateOf(window);
    EXPECT_FALSE(unsaved.saved);
    chooseFile(directory().resolve("unsaved.rkt"));
    exportDesign(window);
    EXPECT_TRUE(stateOf(window) == unsaved);
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("unsaved.rkt")));

    document.setSaved(true);
    const DesignState saved = stateOf(window);
    EXPECT_TRUE(saved.saved);
    chooseFile(directory().resolve("saved.rkt"));
    exportDesign(window);
    EXPECT_TRUE(stateOf(window) == saved);
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("saved.rkt")));
    EXPECT_EQ(saved.options.getFileType(), StorageOptions::FileType::OPENROCKET);
}

TEST_F(RockSimExportTest, ForcesTheExtension)
{
    // FileHelper.forceExtension(file, "rkt"): a name of another extension gets it behind its own,
    // "x.rkt.gz" too, although the chooser's filter shows such files.
    MainWindow& window = open();
    preferences().setShowRocksimFormatWarning(false);
    chooseFile(directory().resolve("plain"));
    exportDesign(window);
    chooseFile(directory().resolve("packed.rkt.gz"));
    exportDesign(window);
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("plain.rkt")));
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("packed.rkt.gz.rkt")));
    EXPECT_EQ(textOfFile(directory().resolve("packed.rkt.gz.rkt")),
              textOfFile(directory().resolve("plain.rkt")));
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "SAVE_FILE"}));
}

TEST_F(RockSimExportTest, TheEditBeingTypedInTheConfigurationDialogIsExported)
{
    // As Save and Save as: a field keeps its focus while a menu bar is used.
    MainWindow&       window = open();
    const std::string before = rockSimTextOf(window.document());
    preferences().setShowRocksimFormatWarning(false);
    ComponentConfigDialog::showDialog(window, services(), window.document(),
                                      ProbeDesign::find(window.document().getRocket(), "BT1"));
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    dialog->activateWindow();
    ASSERT_TRUE(QTest::qWaitFor([dialog] { return QApplication::activeWindow() == dialog; }));
    auto* const length = dialog->findChild<UnitSpinBox*>(QStringLiteral("Length"));
    ASSERT_NE(length, nullptr);
    Gui::Test::typeInto(*length, QStringLiteral("5"));
    ASSERT_NE(ProbeDesign::find(window.document().getRocket(), "BT1").getLength(), 0.05);

    chooseFile(directory().resolve("rocket.rkt"));
    exportDesign(window);
    EXPECT_DOUBLE_EQ(ProbeDesign::find(window.document().getRocket(), "BT1").getLength(), 0.05);
    const std::string written = textOfFile(directory().resolve("rocket.rkt"));
    EXPECT_NE(written, before);
    EXPECT_EQ(written, rockSimTextOf(window.document()));
    // The dialog stays open, as after a Save.
    EXPECT_TRUE(ComponentConfigDialog::isDialogVisible());
}

// --------------------------------------------------------------------- the overwrite question

TEST_F(RockSimExportTest, AnExistingFileIsReplacedOnlyWhenTheUserSaysSo)
{
    // FileHelper.confirmWrite(); the chooser's directory became the default one before it
    // (BasicFrame.java:1740 against 1881), so that it is stored although nothing is written.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("rocket.rkt", "kept");
    preferences().setDefaultDirectory(directory().resolve("before"));
    chooseFile(directory().resolve("rocket"));
    prompts().answerOverwrite(false);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(prompts().prompts().back().texts, QStringList{QStringLiteral("rocket.rkt")});
    EXPECT_EQ(textOfFile(file), "kept");
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(directory().path()));

    chooseFile(file);
    prompts().answerOverwrite(true);
    prompts().answerRockSimExport(true);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()),
              (Kinds{"SAVE_FILE", "OVERWRITE", "SAVE_FILE", "OVERWRITE", "ROCKSIM_EXPORT"}));
    EXPECT_EQ(textOfFile(file), rockSimTextOf(window.document()));
}

// ----------------------------------------------------------------- the warning of the format

/// OpenRocket bug 222: Cancel on the RockSim format warning does not cancel the export
/// (BasicFrame.java:1926 compares showOptionDialog()'s answer with 1; Cancel is 2 and a closed
/// dialog -1). The application's own dialog, left without OK with its box ticked.
class RockSimExportWarningTest : public RockSimExportTest
{
protected:
    /// Exports to a new file and over an existing one, the warning left as @p by says.
    void expectNothingIsWritten(Leaves by)
    {
        MainWindow&                 window = open();
        const std::filesystem::path kept   = directory().write("kept.rkt", "kept");
        RealFormatWarning           warning(prompts());
        chooseFile(directory().resolve("new.rkt"));
        {
            const Gui::Test::NextModalDialog leave(LeaveWarning{.by = by});
            exportDesign(window, &warning);
            EXPECT_TRUE(leave.acted());
        }
        chooseFile(kept);
        prompts().answerOverwrite(true);
        {
            const Gui::Test::NextModalDialog leave(LeaveWarning{.by = by});
            exportDesign(window, &warning);
            EXPECT_TRUE(leave.acted());
        }
        EXPECT_FALSE(std::filesystem::exists(directory().resolve("new.rkt")));
        EXPECT_EQ(textOfFile(kept), "kept");
        // OpenRocket bug 223: 'Do not show this dialog again' is stored at the click, not with
        // the answer: the ticked box stores nothing without OK.
        EXPECT_TRUE(preferences().getShowRocksimFormatWarning());
        // Nothing said either.
        EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "SAVE_FILE", "OVERWRITE"}));
    }

    /// The General page of the preferences dialog over the export's preferences, made anew.
    [[nodiscard]] std::unique_ptr<GeneralPreferencesPanel> generalPage()
    {
        return std::make_unique<GeneralPreferencesPanel>(
            preferences(), prompts(),
            GeneralPreferencesPanel::Environment{
                .defaultUserThrustCurveDirectory = directory().resolve("ThrustCurves"),
                .defaultUserComponentDirectory   = directory().resolve("Components"),
                .openDocuments                   = {}},
            nullptr);
    }
};

TEST_F(RockSimExportWarningTest, CancelEndsTheExport)
{
    expectNothingIsWritten(Leaves::CANCEL);
}

TEST_F(RockSimExportWarningTest, ClosingTheWarningEndsTheExport)
{
    expectNothingIsWritten(Leaves::CLOSE_BUTTON);
}

TEST_F(RockSimExportWarningTest, TheBoxIsStoredWithOkOnly)
{
    // OpenRocket bug 223: 'Do not show this dialog again' is stored at the click, not with the
    // answer (BasicFrame.java:1906-1913).
    MainWindow& window = open();
    chooseFile(directory().resolve("first.rkt"));
    prompts().answerRockSimExport(false, true);
    exportDesign(window);
    EXPECT_TRUE(preferences().getShowRocksimFormatWarning());
    EXPECT_FALSE(std::filesystem::exists(directory().resolve("first.rkt")));

    chooseFile(directory().resolve("second.rkt"));
    prompts().answerRockSimExport(true, true);
    exportDesign(window);
    EXPECT_FALSE(preferences().getShowRocksimFormatWarning());
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("second.rkt")));

    // The next export asks for its file alone.
    chooseFile(directory().resolve("third.rkt"));
    exportDesign(window);
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("third.rkt")));
    EXPECT_EQ(promptKinds(prompts()),
              (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT", "SAVE_FILE", "ROCKSIM_EXPORT", "SAVE_FILE"}));
}

TEST_F(RockSimExportWarningTest, ThePreferenceOffAsksNoWarning)
{
    // Preferences.getShowRockSimFormatWarning(), the preferences' box.
    MainWindow& window = open();
    preferences().setShowRocksimFormatWarning(false);
    chooseFile(directory().resolve("rocket.rkt"));
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("rocket.rkt")));
}

TEST_F(RockSimExportWarningTest, TheBoxOfThePreferencesFollowsTheWarningsAndTurnsItOnAgain)
{
    // The warning's "Do not show this dialog again" and the preferences' "Show warning when saving
    // in RockSim format" (GeneralPreferencesPanel.java:366-375) are one preference, read by the
    // page when it is made.
    MainWindow& window = open();
    chooseFile(directory().resolve("first.rkt"));
    prompts().answerRockSimExport(true, true);
    exportDesign(window);
    {
        const std::unique_ptr<GeneralPreferencesPanel> page = generalPage();
        EXPECT_FALSE(page->rockSimWarning()->isChecked());
        page->rockSimWarning()->click();
        EXPECT_TRUE(page->rockSimWarning()->isChecked());
    }
    chooseFile(directory().resolve("second.rkt"));
    prompts().answerRockSimExport(true);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()),
              (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT", "SAVE_FILE", "ROCKSIM_EXPORT"}));
    EXPECT_TRUE(generalPage()->rockSimWarning()->isChecked());
}

// ------------------------------------------------------------------------------- the messages

TEST_F(RockSimExportTest, AFailedExportSaysSo)
{
    // OpenRocket bug 224: A failed RockSim export says nothing, and the saver's warnings are never
    // shown (saveRockSimFile() returns false for an IOException, which nobody reads). A file whose
    // directory is a file fails on every platform.
    MainWindow& window = open();
    static_cast<void>(directory().write("file", "no directory"));
    const std::filesystem::path target = directory().resolve("file") / "rocket.rkt";
    chooseFile(target);
    prompts().answerRockSimExport(true);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT", "MESSAGE"}));
    const ScriptedUserPrompts::Prompt& message = prompts().prompts().back();
    EXPECT_EQ(message.title, QStringLiteral("Saving failed"));
    ASSERT_EQ(message.texts.size(), 3);
    EXPECT_EQ(message.texts.at(0), QStringLiteral("ERROR"));
    EXPECT_EQ(message.texts.at(1), QStringLiteral("An I/O error occurred while saving:"));
    EXPECT_FALSE(message.texts.at(2).isEmpty());
    EXPECT_EQ(textOfFile(directory().resolve("file")), "no directory");
    EXPECT_EQ(QApplication::overrideCursor(), nullptr);
}

TEST_F(RockSimExportTest, TheExportsWarningsAreShown)
{
    // OpenRocket bug 224: A failed RockSim export says nothing, and the saver's warnings are never
    // shown. A rail button has no place in the file (OpenRocket bug 210).
    MainWindow& window = open();
    auto        button = std::make_unique<RailButton>();
    button->setName("Upper button");
    ProbeDesign::find(window.document().getRocket(), "BT1").addChild(std::move(button));
    chooseFile(directory().resolve("rocket.rkt"));
    prompts().answerRockSimExport(true);
    exportDesign(window);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT", "WARNINGS"}));
    const ScriptedUserPrompts::Prompt& warnings = prompts().prompts().back();
    EXPECT_EQ(warnings.title, QStringLiteral("Warnings while saving file"));
    EXPECT_EQ(
        warnings.texts,
        (QStringList{
            QStringLiteral("The following problems were encountered while saving 'rocket.rkt'."),
            QStringLiteral("Some design features may not have exported correctly."),
            QtStrings::fromUtf8(RockSimExportContext::componentLeftOut("Upper button"))}));
    EXPECT_TRUE(std::filesystem::exists(directory().resolve("rocket.rkt")));
}

// -------------------------------------------------------------------- a window that goes away

TEST_F(RockSimExportTest, AWindowThatWasClosedAsksNothing)
{
    MainWindow& window = open();
    close(window);
    ASSERT_TRUE(window.isClosed());
    exportDesign(window);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(RockSimExportTest, NothingFollowsTheFileQuestionOfAWindowClosedDuringIt)
{
    MainWindow&   window = open();
    ActingPrompts acting(prompts(), ActingPrompts::Before::FILE, [&] { close(window); });
    chooseFile(directory().resolve("rocket.rkt"));
    exportDesign(window, &acting);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_FALSE(preferences().getDefaultDirectory().has_value());
    EXPECT_TRUE(directoryIsEmpty());
}

TEST_F(RockSimExportTest, NothingFollowsTheOverwriteQuestionOfAWindowClosedDuringIt)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("rocket.rkt", "kept");
    ActingPrompts acting(prompts(), ActingPrompts::Before::OVERWRITE, [&] { close(window); });
    chooseFile(file);
    prompts().answerOverwrite(true);
    exportDesign(window, &acting);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(textOfFile(file), "kept");
}

TEST_F(RockSimExportTest, NothingFollowsTheWarningOfAWindowThatWentDuringIt)
{
    // Closed and deleted at once, as a queued deletion runs in the question's own event loop.
    MainWindow&   window = open();
    ActingPrompts acting(prompts(), ActingPrompts::Before::FORMAT_WARNING, [&] {
        close(window);
        QCoreApplication::sendPostedEvents(&window, QEvent::DeferredDelete);
    });
    chooseFile(directory().resolve("rocket.rkt"));
    prompts().answerRockSimExport(true, true);
    exportDesign(window, &acting);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT"}));
    EXPECT_TRUE(preferences().getShowRocksimFormatWarning());
    EXPECT_TRUE(directoryIsEmpty());
}

}  // namespace

}  // namespace QtRocket::Gui
