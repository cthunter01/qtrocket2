#include "exit/DesignTabPrompts.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QString>

#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "exit/SimulationsPrompts.h"

class QWidget;

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

void DesignTabPrompts::queueDesignAnswer(std::string name, DialogAnswer answer)
{
    m_answers.emplace_back(std::move(name), std::move(answer));
}

std::vector<std::string> DesignTabPrompts::takeUnusedDesignAnswers()
{
    std::vector<std::string> names;
    names.reserve(m_answers.size());
    for (const auto& [name, answer] : m_answers)
    {
        names.push_back(name);
    }
    m_answers.clear();
    return names;
}

std::optional<DesignTabPrompts::DialogAnswer> DesignTabPrompts::nextDesignAnswer()
{
    if (m_answers.empty())
    {
        return std::nullopt;
    }
    DialogAnswer answer = std::move(m_answers.front().second);
    m_answers.pop_front();
    return answer;
}

std::optional<DesignTabPrompts::DialogAnswer> DesignTabPrompts::nextAnswerOrCount()
{
    std::optional<DialogAnswer> answer = nextDesignAnswer();
    if (!answer.has_value())
    {
        ++m_unanswered;
    }
    return answer;
}

std::optional<QColor> DesignTabPrompts::askColor(QWidget* parent, const QColor& initial,
                                                 const QString& title)
{
    const std::optional<QColor> answer = SimulationsPrompts::askColor(parent, initial, title);
    if (m_colors)
    {
        m_colors(initial, title, answer);
    }
    return answer;
}

std::optional<UserPrompts::OpenFileAnswer> DesignTabPrompts::askOpenFiles(
    QWidget* parent, const OpenFileRequest& request)
{
    if (!m_openFiles)
    {
        return SimulationsPrompts::askOpenFiles(parent, request);
    }
    m_openFiles(request);
    return delegate().askOpenFiles(parent, request);
}

std::optional<UserPrompts::SaveFileAnswer> DesignTabPrompts::askSaveFile(
    QWidget* parent, const SaveFileRequest& request)
{
    if (m_saveFiles)
    {
        m_saveFiles(request);
    }
    return SimulationsPrompts::askSaveFile(parent, request);
}

std::optional<UserPrompts::ScaleChoice> DesignTabPrompts::askScale(QWidget*            parent,
                                                                   const ScaleRequest& request)
{
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askScale(parent, request);
    }
    const NextModalDialog next(std::move(*answer));
    return widgets().askScale(parent, request);
}

std::optional<UserPrompts::CustomMaterialAnswer> DesignTabPrompts::askCustomMaterial(
    QWidget* parent, const CustomMaterialRequest& request)
{
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askCustomMaterial(parent, request);
    }
    const NextModalDialog next(std::move(*answer));
    return widgets().askCustomMaterial(parent, request);
}

std::optional<std::vector<std::shared_ptr<DecalImage>>> DesignTabPrompts::askExportDecals(
    QWidget* parent, const ExportDecalsRequest& request)
{
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askExportDecals(parent, request);
    }
    const NextModalDialog next(std::move(*answer));
    // The body of WidgetUserPrompts::askExportDecals() (gui/src/main/WidgetUserPrompts.cpp), not a
    // call of widgets().askExportDecals() as the other questions make: that body hands the dialog
    // the WidgetUserPrompts itself, whose message for none ticked would show a real modal box,
    // where the scenario answers it through these prompts. Keep the two bodies alike.
    return ExportDecalSelectionDialog::ask(parent, request, *this);
}

bool DesignTabPrompts::askOverwrite(QWidget* parent, const QString& fileName)
{
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askOverwrite(parent, fileName);
    }
    const NextModalDialog next(std::move(*answer));
    return widgets().askOverwrite(parent, fileName);
}

UserPrompts::OverwriteChoice DesignTabPrompts::askOverwriteAll(QWidget*       parent,
                                                               const QString& fileName)
{
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askOverwriteAll(parent, fileName);
    }
    const NextModalDialog next(std::move(*answer));
    return widgets().askOverwriteAll(parent, fileName);
}

bool DesignTabPrompts::askYesNo(QWidget* parent, const Question& question)
{
    // Without a queued answer of its own: SimulationsPrompts' (its queue, else the script).
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        return SimulationsPrompts::askYesNo(parent, question);
    }
    const NextModalDialog next(std::move(*answer));
    return widgets().askYesNo(parent, question);
}

void DesignTabPrompts::showMessage(QWidget* parent, const Message& message)
{
    // Without a queued answer: the script's record (and the scenario's message observer).
    std::optional<DialogAnswer> answer = nextAnswerOrCount();
    if (!answer.has_value())
    {
        SimulationsPrompts::showMessage(parent, message);
        return;
    }
    const NextModalDialog next(std::move(*answer));
    widgets().showMessage(parent, message);
}

}  // namespace QtRocket::Gui::Test
