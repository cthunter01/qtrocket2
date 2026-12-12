#pragma once

#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/util/Uuid.h"

class QPlainTextEdit;
class QPushButton;

namespace QtRocket
{
class CADataType;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAComponentChooser;

/// The components chosen for one data type of the component analysis' Plot / Export tab, as the
/// rows of its plot and the variables of its export show them (OpenRocket's
/// CAPlotTypeSelector and CAExportPanel each build it: a "Select components" button and a
/// read-only, word-wrapping text area of the chosen components' names, a point smaller than the
/// UI's font, its tooltip the names too, in a scroll pane). The button opens the chooser
/// (CAComponentChooser::choose(): ComponentSelectionDialog over the window, the components of
/// the type offered now), and a confirmed choice becomes the choice (retained: never empty),
/// told by componentsChosen().
///
/// The two looks (Kind): a plot row's (CAPlotTypeSelector: the button "selectComponentButton"
/// above the names, the scroll pane 200 x 60 pixels) and an export variable's (CAExportPanel: the
/// names above the button "selectComponentsBtn", 200 x 50 pixels). The names' area is
/// "selectedComponentsLabel" (Java's fields and locals).
///
/// The chooser must outlive the widget.
class CAComponentChoice final : public QWidget
{
    Q_OBJECT

public:
    /// Whose look (see the class comment).
    enum class Kind
    {
        PLOT_ROW,
        EXPORT_VARIABLE,
    };

    /// The choice of the components of @p type, @p components chosen (their names shown), with
    /// @p chooser.
    CAComponentChoice(Kind kind, const CAComponentChooser& chooser, const CADataType& type,
                      std::vector<Uuid> components, QWidget* parent);
    ~CAComponentChoice() override;
    CAComponentChoice(const CAComponentChoice&)            = delete;
    CAComponentChoice& operator=(const CAComponentChoice&) = delete;
    CAComponentChoice(CAComponentChoice&&)                 = delete;
    CAComponentChoice& operator=(CAComponentChoice&&)      = delete;

    /// The type whose components are chosen.
    [[nodiscard]] const CADataType& type() const noexcept { return *m_type; }
    /// The components chosen, in their order.
    [[nodiscard]] const std::vector<Uuid>& components() const noexcept { return m_components; }

    /// Makes @p type's components @p components the choice and shows their names (Java:
    /// updateSelectedComponentsLabel()); tells nothing.
    void setChoice(const CADataType& type, std::vector<Uuid> components);

    /// Opens the chooser (the button; Java's ActionListener): a confirmed choice becomes the
    /// choice and componentsChosen() tells of it.
    void chooseComponents();

    [[nodiscard]] QPushButton&    selectButton() const noexcept { return *m_button; }
    [[nodiscard]] QPlainTextEdit& namesArea() const noexcept { return *m_names; }
    /// The names shown.
    [[nodiscard]] QString namesText() const;

Q_SIGNALS:
    /// The user confirmed a choice in the chooser: components() is the new one.
    void componentsChosen();

private:
    const CAComponentChooser* m_chooser;
    const CADataType*         m_type;
    std::vector<Uuid>         m_components;
    QPlainTextEdit*           m_names;
    QPushButton*              m_button{nullptr};
};

}  // namespace QtRocket::Gui
