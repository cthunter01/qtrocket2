#include "QtRocket/gui/figure/DesignViewCapture.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <system_error>
#include <vector>

#include <QChar>
#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p codePoint is one of the characters [a-zA-Z0-9.-] keeps.
[[nodiscard]] bool isKeptInFileName(char32_t codePoint) noexcept
{
    return (codePoint >= U'a' && codePoint <= U'z') || (codePoint >= U'A' && codePoint <= U'Z') ||
           (codePoint >= U'0' && codePoint <= U'9') || codePoint == U'.' || codePoint == U'-';
}

/// An ERROR titled "Error" with @p line (Java's JOptionPane.showMessageDialog(this, line,
/// "Error", ERROR_MESSAGE)).
[[nodiscard]] UserPrompts::Message errorMessage(const QString& line)
{
    return {.severity = UserPrompts::Severity::ERROR,
            //: Not translated in OpenRocket (RocketPanel.captureViewScreenshot() and
            //: saveDesignViewToFile())
            .title = DesignViewCapture::tr("Error"),
            .lines = QStringList{line}};
}

}  // namespace

void DesignViewCapture::capture(RocketPanel& panel, const GuiServices& services)
{
    // showCaptureDesignViewDialog(): the dialog is closed before the capture.
    UserPrompts&                                         prompts = services.prompts();
    const QPointer<RocketPanel>                          alive(&panel);
    const std::optional<UserPrompts::CaptureDestination> destination =
        prompts.askCaptureDestination(&panel);
    if (alive.isNull() || !destination.has_value())
    {
        return;
    }

    // captureViewScreenshot(): the view shown (in 3D its frame with the overlay; none from a 3D
    // view that cannot capture).
    const QImage image = panel.captureViewImage();
    if (image.isNull())
    {
        prompts.showMessage(&panel,
                            //: Not translated in OpenRocket (RocketPanel.captureViewScreenshot())
                            errorMessage(tr("Failed to capture design view image.")));
        return;
    }

    switch (*destination)
    {
        case UserPrompts::CaptureDestination::SAVE_TO_FILE:
            saveToFile(panel, services, image);
            return;
        case UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD:
            // copyDesignViewToClipboard(): Qt's clipboard on every platform (class comment).
            QGuiApplication::clipboard()->setImage(image);
            return;
    }
}

void DesignViewCapture::saveToFile(RocketPanel& panel, const GuiServices& services,
                                   const QImage& image)
{
    Preferences&                 preferences = services.preferences();
    UserPrompts&                 prompts     = services.prompts();
    UserPrompts::SaveFileRequest request;
    //: RocketPanel.dlg.captureDesignView.title
    request.title = tr("Capture Design View");
    // FileHelper.PNG_FILTER, chosen, and the accept-all filter of Swing's file chooser.
    request.nameFilters = QStringList{FileNames::pngFilter(), FileNames::allFilesFilter()};
    request.directory   = preferences.getDefaultDirectory().value_or(std::filesystem::path());
    // Suggest a default filename based on the rocket name and view type.
    request.fileName =
        suggestedFileName(QtStrings::fromUtf8(panel.document().getRocket().getName()),
                          RocketPanel::viewTypeText(panel.designViewType()));

    const QPointer<RocketPanel>                      alive(&panel);
    const std::optional<UserPrompts::SaveFileAnswer> answer = prompts.askSaveFile(&panel, request);
    if (alive.isNull() || !answer.has_value())
    {
        return;
    }

    // Save the image: FileHelper.forceExtension(), then confirmWrite().
    const std::filesystem::path file =
        FileNames::forceExtension(answer->file, QStringLiteral("png"));
    std::error_code error;
    if (std::filesystem::exists(file, error))
    {
        const bool overwrite = prompts.askOverwrite(&panel, QtStrings::fromPath(file.filename()));
        if (alive.isNull() || !overwrite)
        {
            return;
        }
    }
    preferences.setDefaultDirectory(answer->directory);

    // ImageIO.write(); its IOException (here also a PNG that cannot be encoded) as a message.
    std::optional<Error>                 failure;
    const Result<std::vector<std::byte>> png = DesignViewImage::pngBytes(image);
    if (!png.has_value())
    {
        failure = png.error();
    }
    else if (const Result<void> written = writeFile(file, *png); !written.has_value())
    {
        failure = written.error();
    }
    if (failure.has_value())
    {
        prompts.showMessage(
            &panel,
            //: Not translated in OpenRocket (RocketPanel.saveDesignViewToFile())
            errorMessage(
                tr("Failed to save image: %1").arg(QtStrings::fromUtf8(failure->message))));
    }
}

QString DesignViewCapture::suggestedFileName(const QString& rocketName, const QString& viewName)
{
    const QString name = rocketName.isEmpty() ? QStringLiteral("rocket") : rocketName;
    return sanitizedFileName(name) + sanitizedFileName(QLatin1Char('_') + viewName) +
           QStringLiteral(".png");
}

QString DesignViewCapture::sanitizedFileName(const QString& text)
{
    QString sanitized;
    sanitized.reserve(text.size());
    for (const char32_t codePoint : text.toUcs4())
    {
        if (isKeptInFileName(codePoint))
        {
            sanitized.append(QChar(static_cast<char16_t>(codePoint)));
        }
        else
        {
            sanitized.append(QLatin1Char('_'));
        }
    }
    return sanitized;
}

}  // namespace QtRocket::Gui
