// The application's UI theme (the user's decisions U-M5-2 to U-M5-4, O-M5-14): the only tests that
// apply the real theme, each under a scoped restore of the style (the object itself), the palette,
// the font and the colour-scheme request (ScopedThemeRestore below, which also fails a test that
// left one of them changed), so that the fixture's guards (GuiTest) find the process as it was.
//
// Offscreen, the platform refuses QStyleHints::setColorScheme() (colorScheme() stays Unknown, and
// nothing emits colorSchemeChanged(): the shell scout's probe, probe-offscreen.log), so every
// explicit theme here shows the fallback, Fusion with ThemePalettes' palette. What cannot be
// tested offscreen, and is checked by hand on macOS, Windows and a Linux desktop (plan 12.6): the
// PLATFORM look (a platform that takes the request), and a real change of the platform's colour
// scheme while the application runs (the tests call ApplicationTheme::platformColorSchemeChanged()
// as the signal would). OpenRocket's own UIThemeTest (its FlatLaf root panes' title bars) is not
// ported (plan 12.6); EveryWindowKindFollowsTheTheme covers its idea: every kind of window
// follows a theme change.

#include "QtRocket/gui/app/ApplicationTheme.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QObject>
#include <QPalette>
#include <QPointer>
#include <QString>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Theme.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/dialogs/plot/SimulationPlotDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/plot/PlotTheme.h"
#include "QtRocket/gui/plot/SimulationPlot.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/ColorSchemeRequest.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/ThemePalettes.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "ScopedApplicationPalette.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestTempDir.h"
#include "dialogs/plot/PlotDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Theme = ThemeController::Theme;
using Look  = ApplicationTheme::Look;

/// The application's look as a test found it, put back exactly when it goes: the colour-scheme
/// request, the style object (by its name when it was destroyed), the palette (unset again when
/// it was not set explicitly) and the font. What it has to put back fails the test: the theme
/// under test should have.
class ScopedThemeRestore
{
public:
    ScopedThemeRestore()
      : m_style(QApplication::style()),
        m_styleName(QApplication::style()->name()),
        m_palette(QGuiApplication::palette()),
        m_paletteExplicit(QCoreApplication::testAttribute(Qt::AA_SetPalette)),
        m_font(QGuiApplication::font()),
        m_request(ColorSchemeRequest::requested())
    {
    }

    ~ScopedThemeRestore()
    {
        if (ColorSchemeRequest::requested() != m_request)
        {
            ADD_FAILURE() << "the colour-scheme request was left behind";
            ColorSchemeRequest::request(m_request);
        }
        if (QApplication::style() != m_style.data())
        {
            ADD_FAILURE() << "the style was left changed";
            if (m_style.isNull())
            {
                QApplication::setStyle(m_styleName);
            }
            else
            {
                QApplication::setStyle(m_style.data());
            }
        }
        if (QGuiApplication::palette() != m_palette)
        {
            ADD_FAILURE() << "the palette was left changed";
            QApplication::setPalette(m_paletteExplicit ? m_palette : QPalette());
        }
        if (QGuiApplication::font() != m_font)
        {
            ADD_FAILURE() << "the font was left changed";
            QApplication::setFont(m_font);
        }
    }

    ScopedThemeRestore(const ScopedThemeRestore&)            = delete;
    ScopedThemeRestore& operator=(const ScopedThemeRestore&) = delete;
    ScopedThemeRestore(ScopedThemeRestore&&)                 = delete;
    ScopedThemeRestore& operator=(ScopedThemeRestore&&)      = delete;

    [[nodiscard]] QStyle*         style() const noexcept { return m_style.data(); }
    [[nodiscard]] const QPalette& palette() const noexcept { return m_palette; }
    [[nodiscard]] const QFont&    font() const noexcept { return m_font; }

private:
    QPointer<QStyle> m_style;
    QString          m_styleName;
    QPalette         m_palette;
    bool             m_paletteExplicit;
    QFont            m_font;
    Qt::ColorScheme  m_request;
};

/// The fixture of the theme's own tests: GuiTest, with the look of the test's start noted (and put
/// back exactly) around each test, and the offscreen platform's refusal of colour-scheme requests
/// checked first.
class ApplicationThemeTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_restore = std::make_unique<ScopedThemeRestore>();
    }

    void TearDown() override
    {
        m_restore = nullptr;
        GuiTest::TearDown();
    }

    [[nodiscard]] const ScopedThemeRestore& startLook() const noexcept { return *m_restore; }

private:
    std::unique_ptr<ScopedThemeRestore> m_restore;
};

/// Expects the application to look as at the start @p start: its style object, palette, font,
/// and no colour scheme asked for.
void expectTheStartsLook(const ScopedThemeRestore& start)
{
    EXPECT_EQ(QApplication::style(), start.style());
    EXPECT_EQ(QGuiApplication::palette(), start.palette());
    EXPECT_EQ(QGuiApplication::font(), start.font());
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Unknown);
}

/// ThemeColors' theme of an explicit @p theme (LIGHT or DARK).
[[nodiscard]] ThemeColors::Theme colorsOfTheme(Theme theme) noexcept
{
    return theme == Theme::DARK ? ThemeColors::Theme::DARK : ThemeColors::Theme::LIGHT;
}

/// Expects @p theme to show @p shown (LIGHT or DARK) as the offscreen platform's fallback: the
/// scheme asked for and Fusion in place of @p startStyle.
void expectTheFallbackStyle(const ApplicationTheme& theme, Theme shown, const QStyle* startStyle)
{
    const Qt::ColorScheme scheme =
        shown == Theme::DARK ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light;
    EXPECT_EQ(theme.currentTheme(), shown);
    EXPECT_EQ(theme.look(), Look::FALLBACK);
    EXPECT_EQ(ColorSchemeRequest::requested(), scheme);
    EXPECT_EQ(QApplication::style()->name(), QStringLiteral("fusion"));
    EXPECT_NE(QApplication::style(), startStyle);
}

/// Expects the application's palette to be ThemePalettes' of @p colors, and ThemeColors, the
/// plots' rule and a widget made now to follow it.
void expectTheFallbackPalette(ThemeColors::Theme colors)
{
    EXPECT_EQ(QGuiApplication::palette(), ThemePalettes::forTheme(colors));
    EXPECT_EQ(ThemeColors::currentTheme(), colors);
    EXPECT_EQ(ThemeColors::color(ThemeColors::Key::CG),
              ThemeColors::themeColor(ThemeColors::Key::CG, colors));
    EXPECT_EQ(PlotTheme::isDark(QGuiApplication::palette()), colors == ThemeColors::Theme::DARK);
    const QWidget widget;
    EXPECT_EQ(ThemeColors::theme(widget.palette()), colors);
}

/// Expects @p theme to show @p shown (LIGHT or DARK) as the offscreen platform's fallback: the
/// scheme asked for, Fusion, the ThemePalettes palette, and ThemeColors and the plots following.
void expectTheFallback(const ApplicationTheme& theme, Theme shown, const QStyle* startStyle)
{
    expectTheFallbackStyle(theme, shown, startStyle);
    expectTheFallbackPalette(colorsOfTheme(shown));
}

/// Counts the application palette and style changes a widget sees.
class LookChanges final : public QObject
{
public:
    LookChanges() { m_widget.installEventFilter(this); }
    ~LookChanges() override                    = default;
    LookChanges(const LookChanges&)            = delete;
    LookChanges& operator=(const LookChanges&) = delete;
    LookChanges(LookChanges&&)                 = delete;
    LookChanges& operator=(LookChanges&&)      = delete;

    [[nodiscard]] int count() const noexcept { return m_count; }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange ||
            event->type() == QEvent::ApplicationPaletteChange)
        {
            ++m_count;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QWidget m_widget;
    int     m_count = 0;
};

// ------------------------------------------------------------------------------------ the start

TEST_F(ApplicationThemeTest, MadeItKeepsTheStartsLook)
{
    const ApplicationTheme theme;
    EXPECT_EQ(theme.currentTheme(), Theme::AUTO);
    EXPECT_EQ(theme.look(), Look::START);
    EXPECT_EQ(theme.fontSize(), std::nullopt);
    expectTheStartsLook(startLook());
}

TEST_F(ApplicationThemeTest, AutoAtTheStartChangesNothing)
{
    ApplicationTheme  theme;
    const LookChanges changes;
    theme.applyTheme(Theme::AUTO);
    EXPECT_EQ(theme.look(), Look::START);
    EXPECT_EQ(changes.count(), 0);
    expectTheStartsLook(startLook());
}

// ------------------------------------------------------------------------------ explicit themes

TEST_F(ApplicationThemeTest, DarkFallsBackToFusionWithFlatLafDark)
{
    ApplicationTheme theme;
    theme.applyTheme(Theme::DARK);
    // The offscreen platform refuses the request.
    ASSERT_NE(QGuiApplication::styleHints()->colorScheme(), Qt::ColorScheme::Dark);
    expectTheFallback(theme, Theme::DARK, startLook().style());
}

TEST_F(ApplicationThemeTest, LightFallsBackToFusionsLightPalette)
{
    ApplicationTheme theme;
    theme.applyTheme(Theme::LIGHT);
    ASSERT_NE(QGuiApplication::styleHints()->colorScheme(), Qt::ColorScheme::Light);
    expectTheFallback(theme, Theme::LIGHT, startLook().style());
}

TEST_F(ApplicationThemeTest, AutoGivesBackTheStartsStyleExactly)
{
    // The start's style object itself, kept while Fusion showed: its name and state are the
    // start's.
    const QString    startName = QApplication::style()->name();
    ApplicationTheme theme;
    for (const Theme shown : {Theme::DARK, Theme::LIGHT})
    {
        theme.applyTheme(shown);
        EXPECT_EQ(theme.look(), Look::FALLBACK);
        theme.applyTheme(Theme::AUTO);
        EXPECT_EQ(theme.look(), Look::START);
        EXPECT_EQ(QApplication::style()->name(), startName);
        expectTheStartsLook(startLook());
    }
}

TEST_F(ApplicationThemeTest, ExplicitThemesShareOneFusion)
{
    ApplicationTheme theme;
    theme.applyTheme(Theme::DARK);
    const QPointer<QStyle> fusion(QApplication::style());
    theme.applyTheme(Theme::LIGHT);
    EXPECT_EQ(QApplication::style(), fusion.data());
    expectTheFallback(theme, Theme::LIGHT, startLook().style());
    theme.applyTheme(Theme::DARK);
    EXPECT_EQ(QApplication::style(), fusion.data());
    expectTheFallback(theme, Theme::DARK, startLook().style());
    // Auto lets go of it.
    theme.applyTheme(Theme::AUTO);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(fusion.isNull());
    expectTheStartsLook(startLook());
}

TEST_F(ApplicationThemeTest, TheCurrentThemeAgainChangesNothing)
{
    ApplicationTheme theme;
    theme.applyTheme(Theme::DARK);
    const QStyle* const fusion = QApplication::style();
    const LookChanges   changes;
    theme.applyTheme(Theme::DARK);
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(QApplication::style(), fusion);
    expectTheFallback(theme, Theme::DARK, startLook().style());
}

TEST_F(ApplicationThemeTest, AnExplicitStartPaletteIsGivenBack)
{
    // A palette set before the theme was made (here a test's) is the start's: Auto sets it again.
    const Gui::Test::ScopedApplicationPalette startPalette(
        Gui::Test::ScopedApplicationPalette::dark());
    const QPalette   explicitPalette = QGuiApplication::palette();
    ApplicationTheme theme;
    theme.applyTheme(Theme::LIGHT);
    expectTheFallback(theme, Theme::LIGHT, startLook().style());
    theme.applyTheme(Theme::AUTO);
    EXPECT_EQ(QGuiApplication::palette(), explicitPalette);
    EXPECT_EQ(ThemeColors::currentTheme(), ThemeColors::Theme::DARK);
    EXPECT_EQ(QApplication::style(), startLook().style());
}

TEST_F(ApplicationThemeTest, DestroyingItGivesBackTheStartsLook)
{
    auto theme = std::make_unique<ApplicationTheme>();
    theme->applyTheme(Theme::DARK);
    theme->applyFontSize(17);
    theme = nullptr;
    expectTheStartsLook(startLook());
}

// ------------------------------------------------------------------------- the platform's scheme

TEST_F(ApplicationThemeTest, ASchemeChangeUnderAutoChangesNothing)
{
    // Under Auto the look is the platform's, which Qt itself changes with the platform's scheme.
    ApplicationTheme  theme;
    const LookChanges changes;
    theme.platformColorSchemeChanged();
    EXPECT_EQ(changes.count(), 0);
    expectTheStartsLook(startLook());
}

TEST_F(ApplicationThemeTest, ASchemeChangeTheFallbackStillNeedsKeepsIt)
{
    // The platform still does not show the scheme asked for: the fallback stays, the same Fusion.
    ApplicationTheme theme;
    theme.applyTheme(Theme::DARK);
    const QStyle* const fusion = QApplication::style();
    const LookChanges   changes;
    theme.platformColorSchemeChanged();
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(QApplication::style(), fusion);
    expectTheFallback(theme, Theme::DARK, startLook().style());
}

// ------------------------------------------------------------------------------- the font size

TEST_F(ApplicationThemeTest, TheFontSizeIsTheStartsFontAtThatSize)
{
    ApplicationTheme theme;
    theme.applyFontSize(17);
    EXPECT_EQ(theme.fontSize(), 17);
    EXPECT_EQ(QGuiApplication::font().pointSize(), 17);
    EXPECT_EQ(QGuiApplication::font().family(), startLook().font().family());
    const QWidget widget;
    EXPECT_EQ(widget.font().pointSize(), 17);
    theme.applyFontSize(std::nullopt);
    EXPECT_EQ(theme.fontSize(), std::nullopt);
    EXPECT_EQ(QGuiApplication::font(), startLook().font());
    EXPECT_THROW(theme.applyFontSize(0), BugError);
    EXPECT_EQ(QGuiApplication::font(), startLook().font());
}

TEST_F(ApplicationThemeTest, TheStoredPreferencesApplyTheThemeAndTheFontSize)
{
    // ApplicationSession's start: UITheme and UIFontSize, at least 8 points
    // (UiPreferences::appliedFontSize()).
    InMemoryPreferences preferences;
    UiPreferences::setTheme(preferences, Theme::DARK);
    UiPreferences::setFontSize(preferences, 6);
    ApplicationTheme theme;
    theme.applyStoredPreferences(preferences);
    expectTheFallback(theme, Theme::DARK, startLook().style());
    EXPECT_EQ(theme.fontSize(), 8);
    EXPECT_EQ(QGuiApplication::font().pointSize(), 8);
}

TEST_F(ApplicationThemeTest, NothingStoredAppliesNothing)
{
    // OpenRocket's "DARK_CONTRAST" is Auto here, and no font size is the platform's font.
    InMemoryPreferences preferences;
    preferences.put("UITheme", "DARK_CONTRAST");
    ApplicationTheme  theme;
    const LookChanges changes;
    theme.applyStoredPreferences(preferences);
    EXPECT_EQ(theme.currentTheme(), Theme::AUTO);
    EXPECT_EQ(theme.fontSize(), std::nullopt);
    EXPECT_EQ(changes.count(), 0);
    expectTheStartsLook(startLook());
}

// ------------------------------------------------------------------------------ the application

/// The windows shown while it lives, each with the style and ThemeColors' theme it was shown in.
class ShownWindows final : public QObject
{
public:
    struct Shown
    {
        std::string        className;
        QString            style;
        ThemeColors::Theme colors;
        int                fontSize;
    };

    ShownWindows() { QCoreApplication::instance()->installEventFilter(this); }
    ~ShownWindows() override { QCoreApplication::instance()->removeEventFilter(this); }
    ShownWindows(const ShownWindows&)            = delete;
    ShownWindows& operator=(const ShownWindows&) = delete;
    ShownWindows(ShownWindows&&)                 = delete;
    ShownWindows& operator=(ShownWindows&&)      = delete;

    [[nodiscard]] const std::vector<Shown>& shown() const noexcept { return m_shown; }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show)
        {
            if (const auto* const widget = qobject_cast<const QWidget*>(watched);
                widget != nullptr && widget->isWindow())
            {
                m_shown.push_back({.className = widget->metaObject()->className(),
                                   .style     = widget->style()->name(),
                                   .colors    = ThemeColors::theme(widget->palette()),
                                   .fontSize  = widget->font().pointSize()});
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::vector<Shown> m_shown;
};

/// The running application over a preferences file of the test's own (as
/// design_window_integration_tests.cpp starts it), whose theme is the real one: the
/// configuration dialog's state forgotten before and after, the session ended before the
/// fixture's restore and guards.
class ApplicationThemeSessionTest : public ApplicationThemeTest
{
protected:
    void SetUp() override
    {
        ApplicationThemeTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    void TearDown() override
    {
        m_session = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        ComponentConfigDialog::forgetPreviousDialogs();
        ApplicationThemeTest::TearDown();
    }

    /// The preferences file, with @p store applied to it, for the next start.
    template <class Store>
    void storePreferences(const Store& store) const
    {
        SettingsPreferences preferences(preferencesFile());
        store(preferences);
        ASSERT_TRUE(preferences.sync().has_value());
    }

    /// Starts the application as main() does, over the test's preferences file.
    ApplicationSession& startApplication()
    {
        auto preferences = std::make_unique<SettingsPreferences>(preferencesFile());
        // No window runs a simulation on its own (GuiTestSupport.h).
        preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        auto context = std::make_unique<ApplicationContext>(
            std::move(preferences), DataPaths::forApplication(),
            std::make_unique<Gui::Test::ScriptedUserPrompts>());
        ApplicationSession::Options options;
        options.lastWindowBehaviour    = WindowManager::LastWindowBehaviour::EXIT;
        Application* const application = Application::current();
        QTROCKET_ASSERT(application != nullptr);
        m_session = std::make_unique<ApplicationSession>(*application, std::move(context), options);
        return *m_session;
    }

    /// Ends the application.
    void quit()
    {
        m_session = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    [[nodiscard]] ApplicationTheme& theme() const
    {
        return m_session->context().applicationTheme();
    }

    /// The window the application started with.
    [[nodiscard]] MainWindow& firstWindow() const
    {
        QTROCKET_ASSERT(m_session->windows().windowCount() > 0);
        return *m_session->windows().windows().front();
    }

    [[nodiscard]] ApplicationSession& session() const { return *m_session; }

private:
    [[nodiscard]] QString preferencesFile() const
    {
        return QtStrings::fromPath(m_directory.resolve("QtRocket.ini"));
    }

    QtRocket::Test::TempDir             m_directory;
    std::unique_ptr<ApplicationSession> m_session;
};

TEST_F(ApplicationThemeSessionTest, TheServicesThemeIsTheApplications)
{
    const ApplicationSession& running  = startApplication();
    const GuiServices&        services = running.context().services();
    EXPECT_EQ(services.themeController(), &running.context().applicationTheme());
    EXPECT_EQ(theme().currentTheme(), Theme::AUTO);
    expectTheStartsLook(startLook());
}

TEST_F(ApplicationThemeSessionTest, TheStartAppliesTheStoredThemeAndFontBeforeTheFirstWindow)
{
    storePreferences([](Preferences& preferences) {
        UiPreferences::setTheme(preferences, Theme::DARK);
        UiPreferences::setFontSize(preferences, 14);
    });
    const ShownWindows shown;
    startApplication();
    expectTheFallback(theme(), Theme::DARK, startLook().style());
    EXPECT_EQ(theme().fontSize(), 14);
    ASSERT_FALSE(shown.shown().empty());
    const ShownWindows::Shown& first = shown.shown().front();
    EXPECT_EQ(first.className, "QtRocket::Gui::MainWindow");
    EXPECT_EQ(first.style, QStringLiteral("fusion"));
    EXPECT_EQ(first.colors, ThemeColors::Theme::DARK);
    EXPECT_EQ(first.fontSize, 14);
    // The end of the application gives the start's look back.
    quit();
    expectTheStartsLook(startLook());
}

TEST_F(ApplicationThemeSessionTest, TheChoiceIsKeptAcrossARestart)
{
    // The UI page (run 2) applies the theme and stores it; the next start applies it again.
    startApplication();
    ThemeController* const controller = session().context().services().themeController();
    ASSERT_NE(controller, nullptr);
    controller->applyTheme(Theme::LIGHT);
    UiPreferences::setTheme(session().context().services().preferences(), Theme::LIGHT);
    ASSERT_TRUE(session().context().preferences().sync().has_value());
    quit();
    expectTheStartsLook(startLook());

    startApplication();
    expectTheFallback(theme(), Theme::LIGHT, startLook().style());
    EXPECT_EQ(UiPreferences::theme(session().context().services().preferences()), Theme::LIGHT);
}

/// Expects the palettes of @p window and of its children (but other windows) to be of @p colors,
/// and their style to be the one named @p style.
void expectPalettesFollow(const QWidget& window, ThemeColors::Theme colors, const QString& style)
{
    const std::string name = window.metaObject()->className();
    EXPECT_EQ(window.style()->name(), style) << name;
    std::vector<const QWidget*> widgets{&window};
    for (const QWidget* const child : window.findChildren<QWidget*>())
    {
        if (!child->isWindow())
        {
            widgets.push_back(child);
        }
    }
    for (const QWidget* const widget : widgets)
    {
        EXPECT_EQ(ThemeColors::theme(widget->palette()), colors)
            << name << ": " << widget->metaObject()->className() << " '"
            << widget->objectName().toStdString() << "'";
    }
}

/// Expects the launch warning in @p window (the preferences dialog's StyledLabel, coloured by
/// key) and the plots in it to show @p colors.
void expectColoursFollow(const QWidget& window, ThemeColors::Theme colors)
{
    if (const auto* const label = window.findChild<StyledLabel*>(QStringLiteral("launchWarning")))
    {
        EXPECT_EQ(label->palette().color(QPalette::WindowText),
                  ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, colors));
    }
    const bool dark = colors == ThemeColors::Theme::DARK;
    for (const rocketplot::PlotWidget* const plot : window.findChildren<rocketplot::PlotWidget*>())
    {
        EXPECT_EQ(plot->theme(), PlotTheme::forPalette(plot->palette()));
        EXPECT_EQ(plot->theme().background.lightnessF() < 0.5F, dark);
    }
}

/// Expects @p window and its children to show @p colors: their palettes, the launch warning's
/// colour by key and the plots' themes.
void expectWindowFollows(const QWidget& window, ThemeColors::Theme colors, const QString& style)
{
    expectPalettesFollow(window, colors, style);
    expectColoursFollow(window, colors);
}

TEST_F(ApplicationThemeSessionTest, EveryWindowKindFollowsTheTheme)
{
    // A design window, the configuration dialog (File > Properties), the preferences dialog and
    // a plot dialog, all open while the theme changes: no Qt warning (the fixture fails on one),
    // and each follows, its children, colours by key and plots too.
    storePreferences(
        [](Preferences& preferences) { UiPreferences::setTheme(preferences, Theme::DARK); });
    startApplication();
    MainWindow& window = firstWindow();
    window.menus().propertiesAction()->trigger();
    const ComponentConfigDialog* const configuration = ComponentConfigDialog::dialog();
    ASSERT_NE(configuration, nullptr);
    const PreferencesDialog&          preferences = session().windows().showPreferences(window);
    const Gui::Test::ExampleDesign    example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const std::shared_ptr<Simulation> simulation = example.simulation(0);
    ASSERT_NE(simulation, nullptr);
    SimulationPlotDialog& plot = SimulationPlotDialog::showPlot(
        session().context().services(), *simulation, Gui::Test::presetConfiguration(0), window);
    plot.plot().setReadoutHook(Gui::Test::silentReadout());
    QCoreApplication::processEvents();
    // What is checked besides the palettes: a colour by key and a plot.
    ASSERT_NE(preferences.findChild<StyledLabel*>(QStringLiteral("launchWarning")), nullptr);
    ASSERT_FALSE(plot.findChildren<rocketplot::PlotWidget*>().isEmpty());

    const std::vector<const QWidget*> windows{&window, configuration, &preferences, &plot};
    const auto expectAll = [&windows](ThemeColors::Theme colors, const QString& style) {
        for (const QWidget* const shown : windows)
        {
            expectWindowFollows(*shown, colors, style);
        }
    };
    const QString fusion    = QStringLiteral("fusion");
    const QString startName = startLook().style()->name();
    expectAll(ThemeColors::Theme::DARK, fusion);
    theme().applyTheme(Theme::LIGHT);
    QCoreApplication::processEvents();
    expectAll(ThemeColors::Theme::LIGHT, fusion);
    theme().applyTheme(Theme::DARK);
    QCoreApplication::processEvents();
    expectAll(ThemeColors::Theme::DARK, fusion);
    theme().applyTheme(Theme::AUTO);
    QCoreApplication::processEvents();
    expectAll(ThemeColors::theme(startLook().palette()), startName);
}

}  // namespace

}  // namespace QtRocket::Gui
