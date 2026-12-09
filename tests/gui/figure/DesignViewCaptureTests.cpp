// The capture of the design view (DesignViewCapture: OpenRocket's
// RocketPanel.showCaptureDesignViewDialog(), saveDesignViewToFile() and
// copyDesignViewToClipboard()) through scripted questions over "A simple model rocket": the file
// question as the probe tools/openrocket-probes/display-settings saw Java's (its CHOOSER lines),
// the PNG written, the overwrite question, the error message, the clipboard, and a panel that
// goes during a question; in 3D (Milestone 6 run 4) the 3D view's frame named after the view, and
// a 3D view that cannot capture. The images hold text: their sizes and validity only.

#include "QtRocket/gui/figure/DesignViewCapture.h"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <QApplication>
#include <QByteArray>
#include <QClipboard>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QSize>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "figure/DesignPinSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DesignViewCaptureTest = Gui::Test::GuiTest;
using Destination           = UserPrompts::CaptureDestination;
using Kind                  = Gui::Test::ScriptedUserPrompts::Kind;

constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

/// Delivers the posted events until the layouts and the figure are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

/// "A simple model rocket" in a document and its design view over the test's services, 1000 x
/// 600 pixels and shown; a temporary directory as the default one.
struct CapturePanel
{
    CapturePanel() : design(QtRocket::Test::loadPinnedDesign("example", kSimpleRocket))
    {
        if (design.document == nullptr)
        {
            return;
        }
        services.preferences().setDefaultDirectory(directory.path());
        panel = std::make_unique<RocketPanel>(*design.document, services.preferences(), nullptr);
        panel->resize(1000, 600);
        panel->show();
        settle();
    }
    ~CapturePanel()
    {
        panel.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    CapturePanel(const CapturePanel&)            = delete;
    CapturePanel& operator=(const CapturePanel&) = delete;
    CapturePanel(CapturePanel&&)                 = delete;
    CapturePanel& operator=(CapturePanel&&)      = delete;

    [[nodiscard]] bool isReady() const noexcept { return panel != nullptr; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return services.prompts(); }
    /// The kinds of the questions and messages so far.
    [[nodiscard]] std::vector<Kind> kinds() const
    {
        std::vector<Kind> kinds;
        for (const Gui::Test::ScriptedUserPrompts::Prompt& prompt : services.prompts().prompts())
        {
            kinds.push_back(prompt.kind);
        }
        return kinds;
    }
    /// The capture, through the test's services.
    void capture() const { DesignViewCapture::capture(*panel, services.services()); }
    /// The panel given the test's services for its 3D views, then showing @p type.
    void show3D(DesignViewType type) const
    {
        panel->setView3DServices(services.services());
        panel->setDesignViewType(type);
        settle();
    }
    /// The default directory now.
    [[nodiscard]] std::optional<std::filesystem::path> defaultDirectory() const
    {
        return services.services().preferences().getDefaultDirectory();
    }

    QtRocket::Test::TempDir      directory;
    Gui::Test::TestGuiServices   services;
    QtRocket::Test::PinnedDesign design;
    std::unique_ptr<RocketPanel> panel;
};

/// The CHOOSER lines of the probe: a rocket's name, a view and the file proposed.
struct FileNameCase
{
    const char* rocket;
    FigureView  view;
    const char* file;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array<FileNameCase, 12> kFileNames{{
    {"A simple model rocket", FigureView::SIDE, "A_simple_model_rocket_Side_view.png"},
    {"A simple model rocket", FigureView::TOP, "A_simple_model_rocket_Top_view.png"},
    {"A simple model rocket", FigureView::BACK, "A_simple_model_rocket_Back_view.png"},
    {"Rocket", FigureView::SIDE, "Rocket_Side_view.png"},
    {"Rocket", FigureView::TOP, "Rocket_Top_view.png"},
    {"Rocket", FigureView::BACK, "Rocket_Back_view.png"},
    {"Cr\u00EApe/Rocket: v2.0*", FigureView::SIDE, "Cr_pe_Rocket__v2.0__Side_view.png"},
    {"Cr\u00EApe/Rocket: v2.0*", FigureView::TOP, "Cr_pe_Rocket__v2.0__Top_view.png"},
    {"Cr\u00EApe/Rocket: v2.0*", FigureView::BACK, "Cr_pe_Rocket__v2.0__Back_view.png"},
    {"rocket.with-dots_and_underscores", FigureView::SIDE,
     "rocket.with-dots_and_underscores_Side_view.png"},
    {"rocket.with-dots_and_underscores", FigureView::TOP,
     "rocket.with-dots_and_underscores_Top_view.png"},
    {"rocket.with-dots_and_underscores", FigureView::BACK,
     "rocket.with-dots_and_underscores_Back_view.png"},
}};
// NOLINTEND(modernize-use-designated-initializers)

void expectFileNames()
{
    for (const FileNameCase& line : kFileNames)
    {
        EXPECT_EQ(DesignViewCapture::suggestedFileName(QString::fromUtf8(line.rocket),
                                                       RocketPanel::viewTypeText(line.view)),
                  QString::fromUtf8(line.file))
            << line.file;
    }
}

TEST_F(DesignViewCaptureTest, TheProposedFileNameIsJavas)
{
    // The probe's CHOOSER lines: "<rocket>_<view>.png", [^a-zA-Z0-9.-] replaced by "_".
    expectFileNames();
    // An empty name is "rocket" (unreachable: a rocket's empty name is "Rocket", as in Java).
    EXPECT_EQ(DesignViewCapture::suggestedFileName(QString(), QStringLiteral("Side view")),
              QStringLiteral("rocket_Side_view.png"));
    // One "_" per code point, beyond U+FFFF too (Java's Pattern matches code points).
    EXPECT_EQ(DesignViewCapture::sanitizedFileName(QString::fromUtf8("a\U0001F680b")),
              QStringLiteral("a_b"));
    EXPECT_EQ(DesignViewCapture::sanitizedFileName(QStringLiteral("Az09.-_ \t")),
              QStringLiteral("Az09.-___"));
}

TEST_F(DesignViewCaptureTest, ClosingTheQuestionCapturesNothing)
{
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.prompts().answerCaptureDestination(std::nullopt);
    panel.capture();
    EXPECT_EQ(panel.kinds(), std::vector<Kind>{Kind::CAPTURE_DESTINATION});
    EXPECT_FALSE(Gui::Test::readClipboardImage().valid);
}

TEST_F(DesignViewCaptureTest, CopyPutsTheViewOnTheClipboard)
{
    // copyDesignViewToClipboard(): the capture of the view at the scroll area's size.
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.prompts().answerCaptureDestination(Destination::COPY_TO_CLIPBOARD);
    panel.capture();
    EXPECT_EQ(panel.kinds(), std::vector<Kind>{Kind::CAPTURE_DESTINATION});
    const Gui::Test::ImageReadback clipboard = Gui::Test::readClipboardImage();
    QGuiApplication::clipboard()->clear();
    EXPECT_TRUE(clipboard.valid);
    EXPECT_EQ(clipboard.size, panel.panel->scrollArea().size());
}

TEST_F(DesignViewCaptureTest, SaveAsksForAPngFileAndWritesIt)
{
    // saveDesignViewToFile(): "Capture Design View", the PNG filter and All Files, the default
    // directory, the proposed name; ".png" forced; the dialog's directory the default one.
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir chosen;
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = chosen.resolve("capture"), .directory = chosen.path(), .saveSimulationData = {}});
    panel.capture();

    EXPECT_EQ(panel.kinds(), (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE}));
    ASSERT_EQ(panel.prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = panel.prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Capture Design View"));
    EXPECT_EQ(request.nameFilters,
              (QStringList{QStringLiteral("PNG image (*.png)"), QStringLiteral("All Files (*)")}));
    EXPECT_EQ(request.directory, panel.directory.path());
    EXPECT_EQ(request.fileName, QStringLiteral("A_simple_model_rocket_Side_view.png"));
    EXPECT_FALSE(request.refuseIllegalNames);
    EXPECT_FALSE(request.saveSimulationData.has_value());

    const Gui::Test::ImageReadback written =
        Gui::Test::readImageFile(chosen.resolve("capture.png"));
    EXPECT_TRUE(written.valid) << written.error.toStdString();
    EXPECT_EQ(written.format, QByteArray("png"));
    EXPECT_EQ(written.size, panel.panel->scrollArea().size());
    EXPECT_FALSE(std::filesystem::exists(chosen.resolve("capture")));
    EXPECT_EQ(panel.defaultDirectory(), chosen.path());
}

TEST_F(DesignViewCaptureTest, TheFileNameNamesTheViewShown)
{
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.panel->setViewType(FigureView::BACK);
    settle();
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(std::nullopt);
    panel.capture();
    ASSERT_EQ(panel.prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(panel.prompts().saveFileRequests().front().fileName,
              QStringLiteral("A_simple_model_rocket_Back_view.png"));
    // Cancelled: the default directory stays.
    EXPECT_EQ(panel.defaultDirectory(), panel.directory.path());
}

TEST_F(DesignViewCaptureTest, TheCaptureOfAThreeDViewIsItsFrameNamedAfterIt)
{
    // captureViewScreenshot() in 3D (Milestone 6 run 4): the 3D view's frame with its overlay at
    // the figure holder's size, the file named after the view shown ("_" + currentViewType).
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.show3D(DesignViewType::FINISHED);
    ASSERT_TRUE(panel.panel->is3D());
    const QtRocket::Test::TempDir chosen;
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = chosen.resolve("capture"), .directory = chosen.path(), .saveSimulationData = {}});
    panel.capture();
    EXPECT_EQ(panel.kinds(), (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE}));
    ASSERT_EQ(panel.prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(panel.prompts().saveFileRequests().front().fileName,
              QStringLiteral("A_simple_model_rocket_3D_Finished.png"));
    const Gui::Test::ImageReadback written =
        Gui::Test::readImageFile(chosen.resolve("capture.png"));
    EXPECT_TRUE(written.valid) << written.error.toStdString();
    EXPECT_EQ(written.format, QByteArray("png"));
    EXPECT_EQ(written.size, panel.panel->figureHolder().size());
}

TEST_F(DesignViewCaptureTest, AThreeDViewThatCannotCaptureIsAnErrorMessage)
{
    // figure3d.captureImage() null (OpenGL unavailable): captureViewScreenshot()'s ERROR "Error",
    // "Failed to capture design view image.", and nothing on the clipboard.
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.services.view3DBackend().setUnavailable(QStringLiteral("no OpenGL here"));
    panel.show3D(DesignViewType::FIGURE_3D);
    panel.prompts().answerCaptureDestination(Destination::COPY_TO_CLIPBOARD);
    panel.capture();
    EXPECT_EQ(panel.kinds(), (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::MESSAGE}));
    const Gui::Test::ScriptedUserPrompts::Prompt& message = panel.prompts().prompts().back();
    EXPECT_EQ(message.title, QStringLiteral("Error"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("ERROR"),
                                          QStringLiteral("Failed to capture design view image.")}));
    EXPECT_FALSE(Gui::Test::readClipboardImage().valid);
}

TEST_F(DesignViewCaptureTest, AnExistingFileIsOverwrittenOnlyWhenConfirmed)
{
    // FileHelper.confirmWrite(): No keeps the file and the default directory; Yes writes.
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir     chosen;
    const std::filesystem::path       file = chosen.write("view.png", "old");
    const UserPrompts::SaveFileAnswer answer{
        .file = file, .directory = chosen.path(), .saveSimulationData = {}};
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(answer);
    panel.prompts().answerOverwrite(false);
    panel.capture();
    EXPECT_EQ(panel.kinds(),
              (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE, Kind::OVERWRITE}));
    EXPECT_EQ(panel.prompts().prompts().back().texts, QStringList{QStringLiteral("view.png")});
    const Result<std::string> kept = readTextFile(file);
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(*kept, "old");
    EXPECT_EQ(panel.defaultDirectory(), panel.directory.path());

    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(answer);
    panel.prompts().answerOverwrite(true);
    panel.capture();
    const Gui::Test::ImageReadback written = Gui::Test::readImageFile(file);
    EXPECT_TRUE(written.valid) << written.error.toStdString();
    EXPECT_EQ(written.size, panel.panel->scrollArea().size());
    EXPECT_EQ(panel.defaultDirectory(), chosen.path());
}

TEST_F(DesignViewCaptureTest, AFailedWriteIsAnErrorMessage)
{
    // ImageIO.write()'s IOException: ERROR "Error", "Failed to save image: " with the reason. The
    // default directory was set before the write.
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir chosen;
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = chosen.resolve("missing") / "view.png",
                                    .directory          = chosen.path(),
                                    .saveSimulationData = {}});
    panel.capture();
    EXPECT_EQ(panel.kinds(),
              (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE, Kind::MESSAGE}));
    const Gui::Test::ScriptedUserPrompts::Prompt& message = panel.prompts().prompts().back();
    EXPECT_EQ(message.title, QStringLiteral("Error"));
    ASSERT_EQ(message.texts.size(), 2);
    EXPECT_EQ(message.texts.at(0), QStringLiteral("ERROR"));
    EXPECT_TRUE(message.texts.at(1).startsWith(QStringLiteral("Failed to save image: ")))
        << message.texts.at(1).toStdString();
    EXPECT_GT(message.texts.at(1).size(), QStringLiteral("Failed to save image: ").size());
    EXPECT_EQ(panel.defaultDirectory(), chosen.path());
}

/// The capture's questions passed on to the test's, with the design view destroyed during one of
/// them (its window closed during the question's event loop).
class ClosingCapturePrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    enum class Question
    {
        DESTINATION,
        SAVE_FILE,
        OVERWRITE,
    };

    ClosingCapturePrompts(UserPrompts& delegate, std::unique_ptr<RocketPanel>& panel,
                          Question question) noexcept
      : ForwardingUserPrompts(delegate), m_panel(&panel), m_question(question)
    {
    }

    [[nodiscard]] std::optional<CaptureDestination> askCaptureDestination(QWidget* parent) override
    {
        closeAt(Question::DESTINATION);
        return ForwardingUserPrompts::askCaptureDestination(parent);
    }
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget*               parent,
                                                            const SaveFileRequest& request) override
    {
        closeAt(Question::SAVE_FILE);
        return ForwardingUserPrompts::askSaveFile(parent, request);
    }
    [[nodiscard]] bool askOverwrite(QWidget* parent, const QString& fileName) override
    {
        closeAt(Question::OVERWRITE);
        return ForwardingUserPrompts::askOverwrite(parent, fileName);
    }

private:
    void closeAt(Question question)
    {
        if (question == m_question)
        {
            m_panel->reset();
        }
    }

    std::unique_ptr<RocketPanel>* m_panel;
    Question                      m_question;
};

/// The capture of @p panel to the file @p file, the panel destroyed during @p question: nothing
/// more is asked, nothing written, the default directory kept.
void expectNothingAfterClosing(CapturePanel& panel, ClosingCapturePrompts::Question question,
                               const std::filesystem::path& file)
{
    ClosingCapturePrompts closing(panel.prompts(), panel.panel, question);
    const GuiServices     services = Gui::Test::withPrompts(panel.services.services(), closing);
    DesignViewCapture::capture(*panel.panel, services);
    EXPECT_EQ(panel.panel, nullptr);
    EXPECT_EQ(panel.defaultDirectory(), panel.directory.path());
    EXPECT_FALSE(Gui::Test::readClipboardImage().valid);
    const Result<std::string> contents = readTextFile(file);
    if (contents.has_value())
    {
        EXPECT_EQ(*contents, "old");
    }
}

TEST_F(DesignViewCaptureTest, ADesignViewGoneDuringTheDestinationQuestionCapturesNothing)
{
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir chosen;
    panel.prompts().answerCaptureDestination(Destination::COPY_TO_CLIPBOARD);
    expectNothingAfterClosing(panel, ClosingCapturePrompts::Question::DESTINATION,
                              chosen.resolve("view.png"));
    EXPECT_EQ(panel.kinds(), std::vector<Kind>{Kind::CAPTURE_DESTINATION});
}

TEST_F(DesignViewCaptureTest, ADesignViewGoneDuringTheFileQuestionWritesNothing)
{
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir chosen;
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = chosen.resolve("view.png"), .directory = chosen.path(), .saveSimulationData = {}});
    expectNothingAfterClosing(panel, ClosingCapturePrompts::Question::SAVE_FILE,
                              chosen.resolve("view.png"));
    EXPECT_FALSE(std::filesystem::exists(chosen.resolve("view.png")));
    EXPECT_EQ(panel.kinds(), (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE}));
}

TEST_F(DesignViewCaptureTest, ADesignViewGoneDuringTheOverwriteQuestionWritesNothing)
{
    CapturePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QtRocket::Test::TempDir chosen;
    const std::filesystem::path   file = chosen.write("view.png", "old");
    panel.prompts().answerCaptureDestination(Destination::SAVE_TO_FILE);
    panel.prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = chosen.path(), .saveSimulationData = {}});
    panel.prompts().answerOverwrite(true);
    expectNothingAfterClosing(panel, ClosingCapturePrompts::Question::OVERWRITE, file);
    EXPECT_EQ(panel.kinds(),
              (std::vector<Kind>{Kind::CAPTURE_DESTINATION, Kind::SAVE_FILE, Kind::OVERWRITE}));
}

}  // namespace

}  // namespace QtRocket::Gui
