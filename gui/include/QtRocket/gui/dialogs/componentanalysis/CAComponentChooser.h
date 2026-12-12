#pragma once

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <QString>

#include "QtRocket/util/Uuid.h"

class QWidget;

namespace QtRocket
{
class CADataType;
class CAParameters;
class OpenRocketDocument;
class Preferences;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The choice of the components a data type of the component analysis' Plot / Export tab shows
/// (a row of its plot, CAPlotTypeSelector; a variable of its export, CAExportPanel): what
/// OpenRocket's ComponentAnalysisPlotExportPanel gives its tabs (getComponentsForType()) and what
/// CAPlotTypeSelector and CAExportPanel each do with it (updateSelectedComponents(), the "Select
/// components" button's ComponentSelectionDialog, the names they show), kept in one place.
///
/// - offered(): the components the analysis has values of @p type for, now
///   (CADataType::calculateComponentsForType() of the parameters' selected configuration: the
///   rocket first, then the active components in tree order). Java caches them until the rocket
///   changes; here they are computed at each call (no cache to keep in step).
/// - retainValid(): the components of a choice that are offered now, in their order, or the
///   rocket when none is (CAPlotConfiguration::retainValidComponentsOrRocket()): what Java does
///   with a choice when a row's type changes and when the chooser is confirmed, and what QtRocket
///   also does at every Plot and Export, so that a component removed or made inactive since it
///   was chosen is dropped (OpenRocket bug 132: Java's Plot fails with an
///   IndexOutOfBoundsException, its Export with a NullPointerException).
/// - choose(): the chooser (ComponentSelectionDialog over the design's tree, the components
///   offered now, the choice selected), and its answer retained (an empty confirmation gives the
///   rocket); nullopt when it was not confirmed.
/// - names(): the components' names joined by ", " (Java's label and its tooltip), each looked up
///   in the design by id; a component the design no longer holds has an empty name (a row whose
///   component went since it was chosen keeps showing the names it was given in Java).
///
/// The chooser itself can be replaced (setChooser(): the tests answer it without a dialog).
/// The document, the parameters and the preferences must outlive the object. GUI thread only.
class CAComponentChooser final
{
public:
    /// The chooser: shows the choice of the ids @p offered over @p parent, with @p selected
    /// selected; the ids confirmed (possibly none), or nullopt when not confirmed.
    using Chooser = std::function<std::optional<std::vector<Uuid>>(
        QWidget* parent, const std::vector<Uuid>& offered, const std::vector<Uuid>& selected)>;

    /// The choices of @p document's components for the analysis of @p parameters (the
    /// parameters of the design's rocket), the chooser's tooltips in the units of
    /// @p preferences; the chooser ComponentSelectionDialog::choose().
    CAComponentChooser(OpenRocketDocument& document, const CAParameters& parameters,
                       const Preferences& preferences);

    /// The components @p type has values for now (see the class comment). Valid until the
    /// rocket's next change.
    [[nodiscard]] std::vector<RocketComponent*> offered(const CADataType& type) const;

    /// The ids of offered(@p type).
    [[nodiscard]] std::vector<Uuid> offeredIds(const CADataType& type) const;

    /// @p selected kept for @p type (see the class comment): never empty.
    [[nodiscard]] std::vector<Uuid> retainValid(const CADataType&     type,
                                                std::span<const Uuid> selected) const;

    /// The chooser over @p parent of the components of @p type, @p selected selected (see the
    /// class comment); the choice retained, or nullopt when not confirmed.
    [[nodiscard]] std::optional<std::vector<Uuid>> choose(QWidget* parent, const CADataType& type,
                                                          const std::vector<Uuid>& selected) const;

    /// The names of the components @p ids, joined by ", " (see the class comment).
    [[nodiscard]] QString names(std::span<const Uuid> ids) const;

    /// Replaces the chooser (the tests'); an empty one is a BugError.
    void setChooser(Chooser chooser);

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }

private:
    OpenRocketDocument* m_document;
    const CAParameters* m_parameters;
    Chooser             m_chooser;
};

}  // namespace QtRocket::Gui
