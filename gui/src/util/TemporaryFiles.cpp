#include "QtRocket/gui/util/TemporaryFiles.h"

#include <filesystem>
#include <memory>
#include <optional>

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTemporaryFile>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui
{

namespace
{

/// The six characters QTemporaryFile and QTemporaryDir replace in a template.
[[nodiscard]] QString uniquePart()
{
    return QStringLiteral("XXXXXX");
}

}  // namespace

TemporaryFiles::TemporaryFiles() = default;

TemporaryFiles::~TemporaryFiles() = default;

std::optional<std::filesystem::path> TemporaryFiles::createFile(const QString& prefix,
                                                                const QString& suffix)
{
    const QTemporaryDir* const directory = madeDirectory();
    if (directory == nullptr)
    {
        return std::nullopt;
    }
    QTemporaryFile file(directory->filePath(prefix + uniquePart() + suffix));
    file.setAutoRemove(false);
    if (!file.open())
    {
        return std::nullopt;
    }
    const QString name = file.fileName();
    file.close();
    return QtStrings::toPath(name);
}

std::optional<std::filesystem::path> TemporaryFiles::createDirectory(const QString& prefix)
{
    const QTemporaryDir* const directory = madeDirectory();
    if (directory == nullptr)
    {
        return std::nullopt;
    }
    QTemporaryDir made(directory->filePath(prefix + uniquePart()));
    if (!made.isValid())
    {
        return std::nullopt;
    }
    made.setAutoRemove(false);
    return QtStrings::toPath(made.path());
}

std::optional<std::filesystem::path> TemporaryFiles::directory() const
{
    if (m_directory == nullptr || !m_directory->isValid())
    {
        return std::nullopt;
    }
    return QtStrings::toPath(m_directory->path());
}

QTemporaryDir* TemporaryFiles::madeDirectory()
{
    // Made again when it went meanwhile: a system may clean its temporary directory while QtRocket
    // runs (systemd-tmpfiles after 10 days), and isValid() says only whether it could be made.
    if (m_directory == nullptr || !m_directory->isValid() ||
        !QFileInfo::exists(m_directory->path()))
    {
        m_directory = std::make_unique<QTemporaryDir>(
            QDir(QDir::tempPath()).filePath(QString::fromLatin1(kDirectoryTemplate)));
    }
    return m_directory->isValid() ? m_directory.get() : nullptr;
}

}  // namespace QtRocket::Gui
