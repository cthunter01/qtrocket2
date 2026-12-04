#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"
#include "exit/SimulationsPrompts.h"

class QWidget;

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The questions of the application in the scenario of the Design tab (DesignTabScenario): those of
/// SimulationsPrompts (the script and its record, the two windows of Save as, the parts library
/// closed, the dialogs of the Motors & Configuration and Flight simulations tabs), and the
/// questions the Design tab's steps ask:
/// - in QtRocket's own dialogs, while the scenario has queued an answer for them
///   (queueDesignAnswer()): the scale dialog (askScale(): ScaleDialog, as WidgetUserPrompts shows
///   it), the custom material dialog (askCustomMaterial(): CustomMaterialDialog), the decal
///   selection of Save decal images (askExportDecals(): ExportDecalSelectionDialog, its message
///   asked of these prompts), the overwrite questions of one image (askOverwrite(): FileHelper's)
///   and of several (askOverwriteAll(): OverwritePrompter's), the yes/no
///   questions (askYesNo(): Revert all, View settings' Save as Default) and the messages
///   (showMessage(): Save as Default's "Settings Saved"), each answered once it is open, inside its
///   modal loop (NextModalDialog), by the next queued answer, in their order (the tool's rule,
///   tools/openrocket-gui-reference, DesignQuestions.java: a dialog that shows takes the next
///   queued answer); such a question asked while no answer is queued goes on to SimulationsPrompts
///   (its queue of the simulations tab's answers for a yes/no question, else the script: no answer
///   scripted fails the test, a message is recorded) and is counted (unansweredDesignQuestions():
///   in a step of the Design tab, a question or message the step has no answer for fails it);
/// - by the script, each first told the scenario while it observes them (the setters below; the
///   scenario records the question and scripts the answer then): the colour choosers (askColor(),
///   told after the script's answer), the file choosers of Select file and of Save decal images'
///   directory (askOpenFiles()) and Save decal images' save chooser (askSaveFile()). Qt's own
///   colour and file dialogs are shown by no test but WidgetUserPrompts' own.
/// The dialogs of the Design tab that QtRocket shows without UserPrompts (View settings, the
/// Preferences dialog) the scenario drives itself.
class DesignTabPrompts final : public SimulationsPrompts
{
public:
    /// What is told a colour chooser: the colour it started with, its title and the script's
    /// answer (nullopt for Cancel).
    using ColorObserver = std::function<void(const QColor& initial, const QString& title,
                                             const std::optional<QColor>& answer)>;
    /// What is told a file chooser that opens files or a directory.
    using OpenFileObserver = std::function<void(const OpenFileRequest& request)>;
    /// What is told a file chooser of a save.
    using SaveFileObserver = std::function<void(const SaveFileRequest& request)>;

    /// The questions of @p scripted, which must outlive this object, but for those above.
    explicit DesignTabPrompts(UserPrompts& scripted) noexcept : SimulationsPrompts(scripted) { }

    /// Queues @p answer, named @p name in the failures, for the next question of QtRocket's
    /// dialogs (see the class comment) that has none (after the answers queued before it).
    void queueDesignAnswer(std::string name, DialogAnswer answer);
    /// The names of the answers no question took, in their order; the queue is emptied.
    [[nodiscard]] std::vector<std::string> takeUnusedDesignAnswers();
    /// The questions of QtRocket's dialogs (see the class comment) asked while no answer was
    /// queued so far.
    [[nodiscard]] std::size_t unansweredDesignQuestions() const noexcept { return m_unanswered; }

    /// Tells @p observer every colour chooser from now on; an empty one tells none.
    void setColorObserver(ColorObserver observer) { m_colors = std::move(observer); }
    /// Tells @p observer every file chooser that opens from now on, in place of
    /// SimulationsPrompts' observer; an empty one gives them back to SimulationsPrompts.
    void setDesignOpenFileObserver(OpenFileObserver observer) { m_openFiles = std::move(observer); }
    /// Tells @p observer every file chooser of a save that is not Save as's from now on; an empty
    /// one tells none.
    void setSaveFileObserver(SaveFileObserver observer) { m_saveFiles = std::move(observer); }

    [[nodiscard]] std::optional<QColor>         askColor(QWidget* parent, const QColor& initial,
                                                         const QString& title) override;
    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* parent, const OpenFileRequest& request) override;
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(
        QWidget* parent, const SaveFileRequest& request) override;
    [[nodiscard]] std::optional<ScaleChoice> askScale(QWidget*            parent,
                                                      const ScaleRequest& request) override;
    [[nodiscard]] std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* parent, const CustomMaterialRequest& request) override;
    [[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* parent, const ExportDecalsRequest& request) override;
    [[nodiscard]] bool            askOverwrite(QWidget* parent, const QString& fileName) override;
    [[nodiscard]] OverwriteChoice askOverwriteAll(QWidget*       parent,
                                                  const QString& fileName) override;
    [[nodiscard]] bool            askYesNo(QWidget* parent, const Question& question) override;
    void                          showMessage(QWidget* parent, const Message& message) override;

private:
    /// The next queued answer, taken from the queue; nullopt when none is queued.
    [[nodiscard]] std::optional<DialogAnswer> nextDesignAnswer();
    /// nextDesignAnswer(), the question counted when none is queued.
    [[nodiscard]] std::optional<DialogAnswer> nextAnswerOrCount();

    std::deque<std::pair<std::string, DialogAnswer>> m_answers;
    ColorObserver                                    m_colors;
    OpenFileObserver                                 m_openFiles;
    SaveFileObserver                                 m_saveFiles;
    std::size_t                                      m_unanswered{0};
};

}  // namespace QtRocket::Gui::Test
