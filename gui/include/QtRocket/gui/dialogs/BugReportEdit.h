#pragma once

#include <QPlainTextEdit>
#include <QSize>

class QMimeData;
class QWidget;

namespace QtRocket::Gui
{

/// The report's field in the Bug report window (dialogs/BugReportDialog): a plain text editor that
/// asks for the size Java's report has and can be made smaller, and that takes the names of files
/// only.
///
/// The report asks for the .ork file that caused the bug. A user who drops that file here, or
/// pastes one he copied in a file manager, would put its whole path into the report, as Qt writes
/// the address of a dropped file: "file:///home/ann/Rockets/a.ork". Here it is "a.ork". Text that
/// is dropped or pasted, the link of a web page too, stays as it is.
class BugReportEdit final : public QPlainTextEdit
{
    Q_OBJECT

public:
    /// The size asked for (Java: scrollPane.setPreferredSize(600, 400)).
    static constexpr int kPreferredWidth  = 600;
    static constexpr int kPreferredHeight = 400;

    explicit BugReportEdit(QWidget* parent = nullptr);
    ~BugReportEdit() override;
    BugReportEdit(const BugReportEdit&)            = delete;
    BugReportEdit& operator=(const BugReportEdit&) = delete;
    BugReportEdit(BugReportEdit&&)                 = delete;
    BugReportEdit& operator=(BugReportEdit&&)      = delete;

    [[nodiscard]] QSize sizeHint() const override;

protected:
    /// What a drop and a paste end in.
    void insertFromMimeData(const QMimeData* source) override;
};

}  // namespace QtRocket::Gui
