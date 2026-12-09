#pragma once

#include <QCoreApplication>
#include <QString>

class QImage;

namespace QtRocket::Gui
{

class GuiServices;
class RocketPanel;

/// The capture of the design view, the footer's "Capture" (OpenRocket's
/// RocketPanel.showCaptureDesignViewDialog(), captureViewScreenshot(), saveDesignViewToFile() and
/// copyDesignViewToClipboard()), which the design window runs when the panel asks for it
/// (RocketPanel::captureRequested()).
///
/// capture() asks where the capture goes (UserPrompts::askCaptureDestination(), "Capture Design
/// View": "Save to file" or "Copy to clipboard"; Escape or the close button: nothing), then makes
/// the image (RocketPanel::captureViewImage(): the view shown at the size of its figure holder; a
/// 2D view re-rendered as Java re-renders it: fitted, at rotation 0, the carets drawn whatever
/// "Show CG/CP" says, no calipers; a 3D view as it shows, its frame with its overlay, Milestone 6
/// run 4; an image that cannot be made, as of a 3D view that is unavailable or failed: ERROR
/// "Error", "Failed to capture design view image.") and then:
/// - "Save to file": asks for the file (UserPrompts::askSaveFile(): titled "Capture Design View",
///   the PNG filter then All Files, in the default directory, suggestedFileName() of the view
///   shown (RocketPanel::designViewType(): "3D Finished" in that 3D view) proposed, no
///   refusal of illegal names: a plain JFileChooser), forces the extension ".png"
///   (FileNames::forceExtension()), asks whether to overwrite a file that exists
///   (UserPrompts::askOverwrite(), FileHelper.confirmWrite()) and, when confirmed, makes the
///   dialog's directory the default one and writes the image as a PNG file (util/FileIo); a
///   failure shows ERROR "Error", "Failed to save image: " with the reason;
/// - "Copy to clipboard": puts the image on the application's clipboard (QClipboard::setImage(),
///   on every platform).
/// The panel may go during any of the questions (its window closed): then nothing more happens.
///
/// Deviations from OpenRocket:
/// - Escape closes the question (CaptureDesignViewDialog; Java's dialog has no key for it).
/// - The file dialog lists the PNG filter first, chosen, then All Files (Java's JFileChooser
///   lists its accept-all filter first and chooses the PNG filter).
/// - The clipboard gets the image through Qt on every platform, which offers it in the platform's
///   own image formats; Java's macOS branch writes a temporary PNG file and runs osascript to put
///   it there as PNG.
/// - The two error messages are translatable (Java writes them as literals).
/// - An image that Qt cannot encode as PNG (none Qt can make) is a failed save, with Qt's reason;
///   Java ignores ImageIO.write()'s false.
class DesignViewCapture final
{
    Q_DECLARE_TR_FUNCTIONS(DesignViewCapture)

public:
    DesignViewCapture() = delete;

    /// The capture of @p panel (see the class comment), its questions through @p services'
    /// prompts with @p panel as their parent, the default directory of @p services' preferences.
    static void capture(RocketPanel& panel, const GuiServices& services);

    /// The file name saveDesignViewToFile() proposes: "<rocket>_<view>.png" with @p rocketName
    /// ("rocket" when it is empty) and @p viewName (the view's name in the view combo box: "Side
    /// view") each passed through sanitizedFileName(): "A simple model rocket" in the side view
    /// gives "A_simple_model_rocket_Side_view.png".
    [[nodiscard]] static QString suggestedFileName(const QString& rocketName,
                                                   const QString& viewName);
    /// replaceAll("[^a-zA-Z0-9.-]", "_") of @p text: every code point but the ASCII letters and
    /// digits, '.' and '-' replaced by one '_' (a code point beyond U+FFFF too: Java's Pattern
    /// matches code points).
    [[nodiscard]] static QString sanitizedFileName(const QString& text);

private:
    /// saveDesignViewToFile() of @p image, made for @p panel.
    static void saveToFile(RocketPanel& panel, const GuiServices& services, const QImage& image);
};

}  // namespace QtRocket::Gui
