#include "QtRocket/gui/main/SvgExport.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <QPointer>
#include <QString>
#include <QStringList>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/SaveFileNames.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p window went, or was closed (MainWindow::isClosed(): hidden, to be deleted), while a
/// question was open: then nothing more is asked, stored or written.
[[nodiscard]] bool windowGone(const QPointer<MainWindow>& window)
{
    const MainWindow* const open = window.data();
    return open == nullptr || open->isClosed();
}

/// The preferences' default directory, or an empty path for the dialog's own choice.
[[nodiscard]] std::filesystem::path defaultDirectory(const Preferences& preferences)
{
    return preferences.getDefaultDirectory().value_or(std::filesystem::path());
}

/// Whether @p file exists (Java: File.exists()); one that cannot be looked at does not.
[[nodiscard]] bool fileExists(const std::filesystem::path& file)
{
    std::error_code error;
    return std::filesystem::exists(file, error);
}

/// Whether the file dialog may be given @p name with the export's suffix to propose in
/// @p directory: not when it is blank (Java's fallbacks, BasicFrame.java:2062-2064 and
/// 2071-2073), nor when a save chooser would not propose its file: the file's name holds one of
/// the characters no chooser proposes, or the chooser's rule refuses the file.
/// OpenRocket bug (to be numbered): The proposed SVG file name is the component's or rocket's
/// name as it is (Java proposes it whatever it holds).
[[nodiscard]] bool isProposableName(std::string_view name, const std::filesystem::path& directory)
{
    if (Strings::javaIsBlank(name))
    {
        return false;
    }
    // The name itself is asked first: a path made of it loses a separator at its start ("/Fins"
    // would be the file "Fins-profile.svg" of the directory, or of the root).
    const QString fileName = QtStrings::fromUtf8(name) + SvgExport::fileSuffix();
    return !SaveFileNames::illegalCharacter(fileName).has_value() &&
           SaveFileNames::isProposable(directory / QtStrings::toPath(fileName), directory);
}

/// The components of @p rocket that @p componentIds name, in their order; an id whose component
/// is not in the rocket (any more) is left out.
[[nodiscard]] std::vector<const RocketComponent*> componentsOf(
    const Rocket& rocket, const std::vector<Uuid>& componentIds)
{
    std::vector<const RocketComponent*> components;
    components.reserve(componentIds.size());
    for (const Uuid& id : componentIds)
    {
        if (const RocketComponent* const component = rocket.findComponent(id); component != nullptr)
        {
            components.push_back(component);
        }
    }
    return components;
}

/// Step a of SvgExport::exportParts(): the options dialog of @p window's design with @p selection
/// selected at first and the stored options in its fields; nullopt for Cancel.
[[nodiscard]] std::optional<UserPrompts::SvgExportChoice> askOptions(
    MainWindow& window, const GuiServices& services, const std::vector<Uuid>& selection)
{
    // new SvgOptionsDialog(BasicFrame.this, document, initiallySelected), setFromPreferences(prefs)
    // and showDialog(): the dialog collects the exportable components itself in Java; here the
    // request brings them, by id.
    OpenRocketDocument& document    = window.document();
    const Preferences&  preferences = services.preferences();
    return services.prompts().askSvgExportOptions(
        &window,
        {.document    = &document,
         .preferences = &preferences,
         .offered     = SvgRocketPartsExporter::collectExportableComponents(document.getRocket()),
         .initialSelection = selection,
         .options          = SvgExport::storedOptions(preferences)});
}

/// Steps d and e of SvgExport::exportParts(): the file asked for over @p window with
/// @p proposedName proposed, its extension forced, its replacement confirmed and the dialog's
/// directory made the default directory; nullopt when the user gave no file, or the window went.
[[nodiscard]] std::optional<std::filesystem::path> askFile(const QPointer<MainWindow>& window,
                                                           const GuiServices&          services,
                                                           const QString&              proposedName)
{
    UserPrompts& prompts     = services.prompts();
    Preferences& preferences = services.preferences();
    // A plain JFileChooser: setFileFilter(FileHelper.SVG_FILTER), chosen, beside its accept-all
    // filter; setCurrentDirectory(defaultDir); setSelectedFile(new File(parentDir, defaultName +
    // fileSuffix)). No title of its own, and no refusal of illegal names (no SaveFileChooser).
    UserPrompts::SaveFileRequest request;
    request.nameFilters        = QStringList{FileNames::svgFilter(), FileNames::allFilesFilter()};
    request.directory          = defaultDirectory(preferences);
    request.fileName           = proposedName + SvgExport::fileSuffix();
    request.refuseIllegalNames = false;
    const std::optional<UserPrompts::SaveFileAnswer> answer =
        prompts.askSaveFile(window.data(), request);
    if (windowGone(window) || !answer.has_value())
    {
        return std::nullopt;
    }
    // FileHelper.forceExtension(chooser.getSelectedFile(), "svg"), then FileHelper.confirmWrite().
    std::filesystem::path file = FileNames::forceExtension(answer->file, QStringLiteral("svg"));
    if (fileExists(file))
    {
        const bool overwrite =
            prompts.askOverwrite(window.data(), QtStrings::fromPath(file.filename()));
        if (windowGone(window) || !overwrite)
        {
            return std::nullopt;
        }
    }
    // swingPrefs.setDefaultDirectory(chooser.getCurrentDirectory()): after the confirmation.
    preferences.setDefaultDirectory(answer->directory);
    return file;
}

}  // namespace

QString SvgExport::proposedFileName(const Rocket& rocket, const std::vector<Uuid>& componentIds,
                                    NameSource source, const std::filesystem::path& directory)
{
    // BasicFrame.java:2060-2075, the Components tab: components != null && !components.isEmpty().
    const std::vector<const RocketComponent*> components =
        source == NameSource::COMPONENTS ? componentsOf(rocket, componentIds)
                                         : std::vector<const RocketComponent*>();
    if (components.size() == 1)
    {
        // getName(), or getComponentName() when it is null or blank; and when no chooser would
        // propose it (isProposableName()).
        const RocketComponent& component = *components.front();
        const std::string      name      = component.getName();
        return isProposableName(name, directory) ? QtStrings::fromUtf8(name)
                                                 : enumText(component.kind());
    }
    if (!components.empty())
    {
        return QStringLiteral("components");
    }
    // document.getRocket().getName(), or "rocket" when it is null or blank; and when no chooser
    // would propose it.
    const std::string name = rocket.getName();
    return isProposableName(name, directory) ? QtStrings::fromUtf8(name) : QStringLiteral("rocket");
}

void SvgExport::exportParts(MainWindow& window, const GuiServices& services,
                            const std::vector<Uuid>& selection, NameSource source)
{
    // A window the WindowManager closed (hidden, still to be deleted) asks nothing, as its Save
    // decal images (DecalExport::exportDecals()).
    if (window.isClosed())
    {
        return;
    }
    UserPrompts&               prompts     = services.prompts();
    Preferences&               preferences = services.preferences();
    const QPointer<MainWindow> alive(&window);

    // a. The options dialog first ("Show SVG options dialog first").
    const std::optional<UserPrompts::SvgExportChoice> choice =
        askOptions(window, services, selection);
    if (windowGone(alive) || !choice.has_value())
    {
        return;  // User cancelled
    }

    // b. All eight preferences, now.
    // OpenRocket bug (to be numbered): The SVG options are stored in two halves
    // (SVGOptionPanel.storePreferences() at the dialog's OK: the part spacing and the crosshair
    // size; BasicFrame.java:2100-2106, after the file and overwrite questions: the other six).
    storeOptions(preferences, choice->options);

    // c. Nothing to draw: said before a file is asked for.
    // OpenRocket bug (to be numbered): An SVG export of nothing is refused only after the file
    // was chosen and its overwrite confirmed (BasicFrame.java:2108-2130: the exporter's
    // IllegalStateException, caught after both questions).
    if (SvgRocketPartsExporter::collectParts(window.document().getRocket(), choice->componentIds)
            .empty())
    {
        prompts.showMessage(&window, nothingToExportMessage());
        return;
    }

    // d and e. "Now show file chooser". The name is that of the entry's components, never of
    // those chosen in the dialog (BasicFrame.java:2057-2075 reads the parameter).
    // OpenRocket bug (to be numbered): The proposed SVG file name is the component's or rocket's
    // name as it is (proposedFileName()).
    const QString proposed =
        proposedFileName(window.document().getRocket(), selection, source,
                         SaveFileNames::chooserDirectory(defaultDirectory(preferences)));
    const std::optional<std::filesystem::path> file = askFile(alive, services, proposed);
    if (!file.has_value())
    {
        return;
    }

    // f. new SVGRocketPartsExporter().export(selectedComponents, target, options).
    const Result<void> exported = SvgRocketPartsExporter::exportTo(
        window.document().getRocket(), choice->componentIds, *file, choice->options);
    if (exported.has_value())
    {
        return;
    }
    // The IllegalStateException (no part: the design changed since step c), or any other
    // exception.
    prompts.showMessage(&window,
                        exported.error().code == ErrorCode::NOT_FOUND
                            ? nothingToExportMessage()
                            : exportFailedMessage(QtStrings::fromUtf8(exported.error().message)));
}

QString SvgExport::fileSuffix()
{
    // BasicFrame.java:2077: fileSuffix = "-profile.svg" (the Components tab's).
    return QStringLiteral("-profile.svg");
}

SvgExportOptions SvgExport::storedOptions(const Preferences& preferences)
{
    // SVGOptionPanel's constructor and SvgOptionsDialog.setFromPreferences(): the eight values as
    // they are stored.
    return {preferences.getSvgStrokeColor(),   preferences.getSvgStrokeWidth(),
            preferences.isSvgDrawCrosshair(),  preferences.getSvgCrosshairColor(),
            preferences.getSvgCrosshairSize(), preferences.isSvgShowLabels(),
            preferences.getSvgLabelColor(),    preferences.getSvgPartSpacing()};
}

void SvgExport::storeOptions(Preferences& preferences, const SvgExportOptions& options)
{
    // BasicFrame.java:2100-2106 (the stroke colour and width, the crosshair, its colour and size,
    // the labels and their colour) and SVGOptionPanel.storePreferences() (the part spacing, and
    // the crosshair size again).
    preferences.setSvgStrokeColor(options.getStrokeColor());
    preferences.setSvgStrokeWidth(options.getStrokeWidthMm());
    preferences.setSvgDrawCrosshair(options.isDrawCrosshair());
    preferences.setSvgCrosshairColor(options.getCrosshairColor());
    preferences.setSvgCrosshairSize(options.getCrosshairSizeMm());
    preferences.setSvgShowLabels(options.isShowLabels());
    preferences.setSvgLabelColor(options.getLabelColor());
    preferences.setSvgPartSpacing(options.getPartSpacingM());
}

UserPrompts::Message SvgExport::nothingToExportMessage()
{
    return {.severity = UserPrompts::Severity::INFORMATION,
            //: main.menu.file.exportAs.SVGProfiles.title
            .title = tr("SVG Profiles"),
            //: main.menu.file.exportAs.SVGProfiles.empty
            .lines = QStringList{tr("This design does not contain components to export.")}};
}

UserPrompts::Message SvgExport::exportFailedMessage(const QString& reason)
{
    return {.severity = UserPrompts::Severity::ERROR,
            //: main.menu.file.exportAs.SVGProfiles.title
            .title = tr("SVG Profiles"),
            //: main.menu.file.exportAs.SVGProfiles.error
            .lines = QStringList{tr("Could not export SVG profiles: %1.").arg(reason)}};
}

}  // namespace QtRocket::Gui
