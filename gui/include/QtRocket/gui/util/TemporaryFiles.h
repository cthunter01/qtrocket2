#pragma once

#include <filesystem>
#include <memory>
#include <optional>

#include <QString>

class QTemporaryDir;

namespace QtRocket::Gui
{

/// The files QtRocket makes for itself while it runs, in one temporary directory of its own: the
/// copies of decal images the decal editor gives the user's graphics editor ("OR_graphics..."
/// files, util/DecalEditor; OpenRocket's File.createTempFile() in EditDecalHelper.launchEditor()),
/// the directories of the textures Create texture makes ("OR_texture_...",
/// AppearancePanel.handleCreateTexture()'s Files.createTempDirectory()) and the PDFs of Print
/// design info's previews ("QtRocket-....pdf", main/PrintDesignInfo; PrintDialog.generateReport()'s
/// File.createTempFile()), of which that of a failed preview goes at once. The directory is made in
/// the system's temporary directory (QDir::tempPath()) at the first file, and removed with all it
/// holds when this object goes (the orchestrator's decision O-M5-21: one per-process
/// QTemporaryDir). The application's (app/ApplicationContext, GuiServices::temporaryFiles()) lives
/// as long as QtRocket runs; a test's (TestGuiServices) as long as the test.
///
/// Deviation from OpenRocket: the files go when QtRocket ends (the user's decision U-M5-1). Java
/// leaves the decal editor's files in the system's temporary directory for good, and marks the
/// textures' (their directories stay, being not empty at that moment) and the previews'
/// deleteOnExit().
///
/// GUI thread only (as everything that reaches it through the services). Not copyable or movable.
class TemporaryFiles final
{
public:
    /// The template of the directory's name in QDir::tempPath(): "QtRocket-" and six characters
    /// QTemporaryDir picks.
    static constexpr const char* kDirectoryTemplate = "QtRocket-XXXXXX";

    TemporaryFiles();
    ~TemporaryFiles();
    TemporaryFiles(const TemporaryFiles&)            = delete;
    TemporaryFiles& operator=(const TemporaryFiles&) = delete;
    TemporaryFiles(TemporaryFiles&&)                 = delete;
    TemporaryFiles& operator=(TemporaryFiles&&)      = delete;

    /// A new empty file in the directory, named @p prefix, six characters QTemporaryFile picks
    /// and @p suffix (Java's File.createTempFile(prefix, suffix), which puts digits between the
    /// two): its path, or nullopt when it could not be made (the directory could not be made, or
    /// @p suffix names a directory that does not exist: "OR_graphics" with ".b/c" of the name
    /// "decals/a.b/c", as Java's createTempFile() fails then). The file stays until the directory
    /// goes.
    [[nodiscard]] std::optional<std::filesystem::path> createFile(const QString& prefix,
                                                                  const QString& suffix);

    /// A new empty directory in the directory, named @p prefix and six characters QTemporaryDir
    /// picks (Java's Files.createTempDirectory(prefix)): its path, or nullopt when it could not be
    /// made. It stays until the directory goes.
    [[nodiscard]] std::optional<std::filesystem::path> createDirectory(const QString& prefix);

    /// The directory, once a file or a directory was asked for and it could be made; nullopt
    /// before.
    [[nodiscard]] std::optional<std::filesystem::path> directory() const;

private:
    /// The directory, made now when it was not yet (or could not be made before), and again when it
    /// went meanwhile (a system may clean its temporary directory); null when it cannot be made.
    [[nodiscard]] QTemporaryDir* madeDirectory();

    std::unique_ptr<QTemporaryDir> m_directory;
};

}  // namespace QtRocket::Gui
