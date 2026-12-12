#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"

#include <memory>
#include <optional>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui::Test
{

std::unique_ptr<OpenRocketDocument> caEstesAlphaIIIDocument()
{
    QtRocket::Test::TestEstesAlphaIII estes;
    estes.rocket->setSelectedConfiguration(QtRocket::Test::testFcid(0));
    return OpenRocketDocumentFactory::createDocumentFromRocket(std::move(estes.rocket));
}

std::unique_ptr<OpenRocketDocument> caSimpleModelRocketDocument()
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample("example-a-simple-model-rocket");
    if (example == nullptr)
    {
        ADD_FAILURE() << "No example \"A simple model rocket\"";
        return OpenRocketDocumentFactory::createNewRocket();
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded)
    {
        ADD_FAILURE() << "\"A simple model rocket\" did not load: " << loaded.error().message;
        return OpenRocketDocumentFactory::createNewRocket();
    }
    return std::move(loaded->document);
}

CADesignView::CADesignView(std::unique_ptr<OpenRocketDocument> document)
  : m_document(std::move(document)),
    m_panel(std::make_unique<RocketPanel>(*m_document, m_services.preferences(), nullptr))
{
}

CADesignView::~CADesignView()
{
    // The design view before its document.
    m_panel.reset();
    m_document.reset();
}

Rocket& CADesignView::rocket() const
{
    return m_document->getRocket();
}

std::unique_ptr<ComponentAnalysisDialog> CADesignView::makeDialog(
    const std::optional<ComponentAnalysisDialog::Settings>& settings)
{
    return std::make_unique<ComponentAnalysisDialog>(*m_document, *m_panel, m_services.services(),
                                                     settings, nullptr);
}

}  // namespace QtRocket::Gui::Test
