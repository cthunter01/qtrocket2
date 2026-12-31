// The items of the Appearance tab's texture combo box (Java: DecalModel, swing
// gui/adaptors/DecalModel.java): "<none>" and the document's decal images, the selected item, the
// choices, the list following the document, Delete's removal and the hover preview's data.
// OpenRocket has no test of it: its values are pinned from tools/openrocket-probes/decal-model (the
// sections
// "== example items", "== example selection", "== inside usage", "== registered files" and "==
// deletion"), with QtRocket's differences beside Java's results.

#include "QtRocket/gui/widgets/DecalListModel.h"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractItemModelTester>
#include <QImage>
#include <QModelIndex>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Signal.h"
#include "SimulationRunTestSupport.h"
#include "TestTempDir.h"
#include "binding/BindingTestSupport.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "document/TestAttachments.h"
#include "util/SvgPictures.h"
#include "widgets/DecalTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DecalListModelTest = Test::GuiTest;
using Side               = AppearanceEditing::Side;
using Test::AppearanceSection;
using Test::componentNamed;
using Test::copyDecalFixture;
using Test::EveryKindDesign;
using Test::ExampleDesign;
using Test::itemTexts;
using Test::outsideImageOf;
using Test::RocketEventRecorder;

/// An object of another class than AppearanceEditing, for a selection of it.
struct OtherObject
{
    int value = 0;
};

/// A picture of tests/data/decals: its file, its size and its preview's size.
struct PicturePin
{
    const char* file = nullptr;
    QSize       source;
    QSize       preview;
};

/// Probe "== registered files": the icons 48x32, 140x93, 35x140, 64x48 and 40x30.
constexpr std::array<PicturePin, 5> kPictures{{
    {.file = "small.png", .source = {48, 32}, .preview = {48, 32}},
    {.file = "wide.png", .source = {300, 200}, .preview = {140, 93}},
    {.file = "tall.png", .source = {40, 160}, .preview = {35, 140}},
    {.file = "photo.jpg", .source = {64, 48}, .preview = {64, 48}},
    {.file = "pattern.gif", .source = {40, 30}, .preview = {40, 30}},
}};

/// The items of "A simple model rocket" (probe "== example items").
[[nodiscard]] QStringList exampleItems()
{
    return {QStringLiteral("<none>"), QStringLiteral("decals/BodyStripe.png"),
            QStringLiteral("decals/TailStripe.png")};
}

/// Registers the file @p file in @p document as Select file does: its image.
std::shared_ptr<DecalImage> registerFile(OpenRocketDocument&          document,
                                         const std::filesystem::path& file)
{
    return document.getDecalImage(FileSystemAttachmentFactory::getFileAttachment(file));
}

/// The row of the image named @p name in @p model; a failure and 0 for none.
[[nodiscard]] int rowOf(const DecalListModel& model, const QString& name)
{
    const int row = static_cast<int>(itemTexts(model).indexOf(name));
    if (row < 0)
    {
        ADD_FAILURE() << "no item " << name.toStdString();
        return 0;
    }
    return row;
}

TEST_F(DecalListModelTest, ListsNoneAloneForADesignWithoutDecals)
{
    const EveryKindDesign   design;
    const AppearanceSection section(design.component(ComponentKind::BODY_TUBE));
    DecalListModel          model(*design.document, section.selection(), Side::OUTSIDE, nullptr);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(itemTexts(model), QStringList{QStringLiteral("<none>")});
    EXPECT_EQ(DecalListModel::noneText(), QStringLiteral("<none>"));
    EXPECT_EQ(model.selectedRow(), 0);
    EXPECT_EQ(model.activeDecal(), nullptr);
    EXPECT_EQ(model.imageAt(0), nullptr);
    EXPECT_TRUE(model.images().empty());
    EXPECT_EQ(model.data(model.index(0, 0), Qt::EditRole).toString(), QStringLiteral("<none>"));
    EXPECT_FALSE(model.data(model.index(0, 0), Qt::ToolTipRole).isValid());
    EXPECT_EQ(model.side(), Side::OUTSIDE);
    EXPECT_EQ(&model.document(), design.document.get());
    EXPECT_TRUE(model.isValid());
}

TEST_F(DecalListModelTest, ListsTheDocumentsImagesByNameAndSelectsTheSectionsImage)
{
    // Probe "== example items": the same items for every component; the selected item is the
    // builder's image.
    const ExampleDesign     example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&     document = example.document();
    const AppearanceSection nose(componentNamed(document, "Nose cone"));
    const AppearanceSection tube(componentNamed(document, "Body tube"));
    const AppearanceSection fins(componentNamed(document, "Trapezoidal fin set"));
    const DecalListModel    noseModel(document, nose.selection(), Side::OUTSIDE, nullptr);
    const DecalListModel    tubeModel(document, tube.selection(), Side::OUTSIDE, nullptr);
    const DecalListModel    finModel(document, fins.selection(), Side::OUTSIDE, nullptr);
    EXPECT_EQ(itemTexts(noseModel), exampleItems());
    EXPECT_EQ(itemTexts(tubeModel), exampleItems());
    EXPECT_EQ(noseModel.selectedRow(), 0);
    EXPECT_EQ(noseModel.activeDecal(), nullptr);
    EXPECT_EQ(tubeModel.selectedRow(), 1);
    ASSERT_NE(tubeModel.activeDecal(), nullptr);
    EXPECT_EQ(tubeModel.activeDecal()->getName(), "decals/BodyStripe.png");
    EXPECT_EQ(finModel.selectedRow(), 2);
    EXPECT_EQ(finModel.imageAt(2), document.getDecalList().at(1));
}

TEST_F(DecalListModelTest, InsideSectionShowsTheInsideImage)
{
    const ExampleDesign example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument& document = example.document();
    RocketComponent&    tube     = componentNamed(document, "Body tube");
    dynamic_cast<InsideColorComponent&>(tube).getInsideColorComponentHandler().setInsideAppearance(
        tube.getAppearance());
    const AppearanceSection section(tube);
    const DecalListModel    outside(document, section.selection(), Side::OUTSIDE, nullptr);
    DecalListModel          inside(document, section.selection(), Side::INSIDE, nullptr);
    EXPECT_EQ(inside.selectedRow(), 1);
    ASSERT_TRUE(inside.choose(2));
    EXPECT_EQ(inside.selectedRow(), 2);
    EXPECT_EQ(outside.selectedRow(), 1);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
}

TEST_F(DecalListModelTest, RefusesAMissingOrForeignSelectionAndAnInsideOfNone)
{
    const EveryKindDesign   design;
    const AppearanceSection section(design.component(ComponentKind::MASS_COMPONENT));
    EXPECT_THROW(
        static_cast<void>(DecalListModel(*design.document, nullptr, Side::OUTSIDE, nullptr)),
        BugError);
    // A mass component is no InsideColorComponent: its model has no inside section.
    EXPECT_THROW(static_cast<void>(
                     DecalListModel(*design.document, section.selection(), Side::INSIDE, nullptr)),
                 BugError);
    Signal<>    changed;
    OtherObject object;
    const auto  other = ObjectSelection::make<OtherObject>(object, changed);
    EXPECT_THROW(static_cast<void>(DecalListModel(*design.document, other, Side::OUTSIDE, nullptr)),
                 BugError);
}

TEST_F(DecalListModelTest, ChoosingAnItemSetsTheImageOnEverySelectedComponent)
{
    // Probe "== example selection": chosen 2 gives the builder TailStripe, chosen 0 no image.
    const ExampleDesign     example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&     document = example.document();
    RocketComponent&        tube     = componentNamed(document, "Body tube");
    RocketComponent&        nose     = componentNamed(document, "Nose cone");
    const std::array        others{&nose};
    const AppearanceSection section(tube, others);
    DecalListModel          model(document, section.selection(), Side::OUTSIDE, nullptr);
    const QSignalSpy        selection(&model, &DecalListModel::selectionChanged);

    ASSERT_TRUE(model.choose(2));
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/TailStripe.png"));
    EXPECT_EQ(outsideImageOf(nose), std::optional<std::string>("decals/TailStripe.png"));
    EXPECT_EQ(model.selectedRow(), 2);
    EXPECT_EQ(selection.count(), 1);

    ASSERT_TRUE(model.choose(0));
    EXPECT_EQ(outsideImageOf(tube), std::nullopt);
    EXPECT_EQ(outsideImageOf(nose), std::nullopt);
    EXPECT_EQ(model.selectedRow(), 0);
    EXPECT_EQ(section.editing().builder(Side::OUTSIDE).getImage(), std::nullopt);
    EXPECT_EQ(selection.count(), 2);
    EXPECT_THROW(static_cast<void>(model.choose(3)), BugError);
}

TEST_F(DecalListModelTest, ChoosingTheSelectedItemWritesItAgain)
{
    // Java's TextureComboBox.handleSelectionChange(): a re-chosen item is set again.
    const ExampleDesign       example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&       document = example.document();
    const AppearanceSection   section(componentNamed(document, "Body tube"));
    DecalListModel            model(document, section.selection(), Side::OUTSIDE, nullptr);
    const QSignalSpy          selection(&model, &DecalListModel::selectionChanged);
    const RocketEventRecorder events(document.getRocket());
    ASSERT_TRUE(model.choose(1));
    EXPECT_EQ(events.types(), std::vector<int>{ComponentChangeEvent::kNonFunctionalChange});
    EXPECT_EQ(model.selectedRow(), 1);
    EXPECT_EQ(selection.count(), 0);
}

TEST_F(DecalListModelTest, FollowsTheDocumentsImages)
{
    const ExampleDesign            example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&            document = example.document();
    RocketComponent&               nose     = componentNamed(document, "Nose cone");
    const AppearanceSection        section(componentNamed(document, "Body tube"));
    DecalListModel                 model(document, section.selection(), Side::OUTSIDE, nullptr);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    const QSignalSpy               resets(&model, &DecalListModel::modelReset);
    const QSignalSpy               selection(&model, &DecalListModel::selectionChanged);

    // An image registered (no event), then any change of the document.
    static_cast<void>(document.getDecalImage(
        std::make_shared<QtRocket::Test::MemoryAttachment>("decals/Added.png", "bytes")));
    EXPECT_EQ(model.rowCount(), 3);
    nose.setName("Nose");
    EXPECT_EQ(itemTexts(model),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/Added.png"),
                           QStringLiteral("decals/BodyStripe.png"),
                           QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(resets.count(), 1);
    EXPECT_EQ(model.selectedRow(), 2);
    EXPECT_EQ(selection.count(), 1);

    // Removed from the document: off the components, out of the list.
    document.addUndoPosition("Remove");
    ASSERT_TRUE(document.removeDecal(document.findDecalImage("decals/BodyStripe.png").get()));
    EXPECT_EQ(itemTexts(model),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/Added.png"),
                           QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(resets.count(), 2);
    // Probe "== deletion": a builder that still names an image the document no longer lists
    // selects "<none>".
    EXPECT_EQ(section.editing().builder(Side::OUTSIDE).getImage(),
              std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(model.selectedRow(), 0);
    EXPECT_EQ(model.activeDecal(), nullptr);

    // The undo of the removal gives the components the image back; the list stays without it, as
    // in Java, and so the selected item is "<none>".
    document.undo();
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(section.editing().builder(Side::OUTSIDE).getImage(),
              std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(model.selectedRow(), 0);
}

TEST_F(DecalListModelTest, DeleteDecalRemovesTheImageAndChoosesNone)
{
    // Probe "== deletion": deleteDecal true, the builder and the tube without an image, the list
    // without it; false again, and for an image the document never had.
    const ExampleDesign               example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&               document = example.document();
    RocketComponent&                  tube     = componentNamed(document, "Body tube");
    const AppearanceSection           section(tube);
    DecalListModel                    model(document, section.selection(), Side::OUTSIDE, nullptr);
    const std::shared_ptr<DecalImage> body = model.activeDecal();
    ASSERT_NE(body, nullptr);
    EXPECT_EQ(document.countDecalUsage(*body), 1);
    EXPECT_TRUE(model.deleteDecal(*body));
    EXPECT_EQ(section.editing().builder(Side::OUTSIDE).getImage(), std::nullopt);
    EXPECT_EQ(outsideImageOf(tube), std::nullopt);
    EXPECT_EQ(itemTexts(model),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(model.selectedRow(), 0);
    EXPECT_FALSE(model.deleteDecal(*body));
    const DecalImage foreign(
        std::make_shared<QtRocket::Test::MemoryAttachment>("decals/Stranger.png", "bytes"));
    EXPECT_FALSE(model.deleteDecal(foreign));
}

TEST_F(DecalListModelTest, ChoosesNothingOnceTheTabsModelHasGone)
{
    const ExampleDesign example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument& document = example.document();
    RocketComponent&    tube     = componentNamed(document, "Body tube");
    AppearanceSection   section(tube);
    DecalListModel      model(document, section.selection(), Side::OUTSIDE, nullptr);
    section.destroyModel();
    EXPECT_FALSE(model.isValid());
    EXPECT_FALSE(model.choose(2));
    EXPECT_FALSE(model.chooseImage("decals/TailStripe.png"));
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
    // The selected item stays what it was; the list still follows the document.
    EXPECT_EQ(model.selectedRow(), 1);
    tube.setName("Tube");
    EXPECT_EQ(model.selectedRow(), 1);
    EXPECT_EQ(model.rowCount(), 3);
}

TEST_F(DecalListModelTest, PreviewOfNoneIsThePlaceholder)
{
    // Probe "== example items": preview 0.
    const ExampleDesign     example(ExampleDesign::kSimpleModelRocket);
    const AppearanceSection section(componentNamed(example.document(), "Body tube"));
    const DecalListModel    model(example.document(), section.selection(), Side::OUTSIDE, nullptr);
    const DecalListModel::PreviewData none = model.previewData(0);
    EXPECT_EQ(none.title, QStringLiteral("No texture applied (solid color only)"));
    EXPECT_TRUE(none.placeholder);
    EXPECT_TRUE(none.image.isNull());
    EXPECT_TRUE(none.usage.isEmpty());
    EXPECT_THROW(static_cast<void>(model.previewData(3)), BugError);
}

TEST_F(DecalListModelTest, PreviewOfAnImageHasItsNameItsPictureAndItsUses)
{
    // Probe "== example items": previews 1 and 2 (64 x 64 pictures). Java gives each use as the
    // component's name alone (its Translator.get(base, text)); OpenRocket bug 100: "<name>
    // (outside)", DecalModel.preview.componentOutside.
    const ExampleDesign     example(ExampleDesign::kSimpleModelRocket);
    const AppearanceSection section(componentNamed(example.document(), "Body tube"));
    const DecalListModel    model(example.document(), section.selection(), Side::OUTSIDE, nullptr);
    const DecalListModel::PreviewData body = model.previewData(1);
    EXPECT_EQ(body.title, QStringLiteral("decals/BodyStripe.png"));
    EXPECT_FALSE(body.placeholder);
    EXPECT_EQ(body.image.size(), QSize(64, 64));
    EXPECT_EQ(body.usage, QStringList{QStringLiteral("Body tube (outside)")});
    const DecalListModel::PreviewData tail = model.previewData(2);
    EXPECT_EQ(tail.usage, QStringList{QStringLiteral("Trapezoidal fin set (outside)")});
}

TEST_F(DecalListModelTest, PreviewListsTheInsideUseAfterTheOutsideOne)
{
    // Probe "== inside usage": Java's [Body tube, Body tube, Trapezoidal fin set], the names alone;
    // OpenRocket bug 100: each with "(outside)" or "(inside)", as DecalModel.preview.
    // componentOutside and componentInside say.
    const ExampleDesign             example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&             document = example.document();
    RocketComponent&                tube     = componentNamed(document, "Body tube");
    RocketComponent&                fins     = componentNamed(document, "Trapezoidal fin set");
    const std::optional<Appearance> stripe   = tube.getAppearance();
    dynamic_cast<InsideColorComponent&>(tube).getInsideColorComponentHandler().setInsideAppearance(
        stripe);
    dynamic_cast<InsideColorComponent&>(fins).getInsideColorComponentHandler().setInsideAppearance(
        stripe);
    const AppearanceSection section(tube);
    const DecalListModel    model(document, section.selection(), Side::OUTSIDE, nullptr);
    EXPECT_EQ(
        model.previewData(1).usage,
        (QStringList{QStringLiteral("Body tube (outside)"), QStringLiteral("Body tube (inside)"),
                     QStringLiteral("Trapezoidal fin set (inside)")}));
    EXPECT_EQ(document.countDecalUsage(*model.imageAt(1)), 3);
}

/// Copies the pictures of kPictures and broken.png into @p directory and registers them in
/// @p document as Select file does, with a file that has gone ("gone/missing.png").
void registerFixtures(OpenRocketDocument& document, const std::filesystem::path& directory)
{
    for (const PicturePin& picture : kPictures)
    {
        const std::filesystem::path file = copyDecalFixture(picture.file, directory);
        EXPECT_EQ(Gui::Test::readImageFile(file).size, picture.source) << picture.file;
        static_cast<void>(registerFile(document, file));
    }
    const std::filesystem::path broken = copyDecalFixture("broken.png", directory);
    EXPECT_FALSE(Gui::Test::readImageFile(broken).valid);
    static_cast<void>(registerFile(document, broken));
    static_cast<void>(registerFile(document, directory / "gone" / "missing.png"));
}

/// Checks the previews of kPictures in @p model: their pictures' sizes, without uses.
void expectPicturePreviews(const DecalListModel& model)
{
    for (const PicturePin& picture : kPictures)
    {
        const DecalListModel::PreviewData data = model.previewData(
            rowOf(model, QStringLiteral("decals/") + QString::fromLatin1(picture.file)));
        EXPECT_EQ(data.image.size(), picture.preview) << picture.file;
        EXPECT_TRUE(data.usage.isEmpty());
    }
}

TEST_F(DecalListModelTest, PreviewPicturesFitIntoTheirBoundNeverEnlarged)
{
    // Probe "== registered files": no picture for the broken file and for one that has gone (where
    // Java reports the DecalNotFoundException: see the deviations).
    const QtRocket::Test::TempDir directory;
    const ExampleDesign           example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&           document = example.document();
    const AppearanceSection       section(componentNamed(document, "Nose cone"));
    DecalListModel                model(document, section.selection(), Side::OUTSIDE, nullptr);
    registerFixtures(document, directory.resolve("a"));
    model.refresh();
    EXPECT_EQ(
        itemTexts(model),
        (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/BodyStripe.png"),
                     QStringLiteral("decals/TailStripe.png"), QStringLiteral("decals/broken.png"),
                     QStringLiteral("decals/missing.png"), QStringLiteral("decals/pattern.gif"),
                     QStringLiteral("decals/photo.jpg"), QStringLiteral("decals/small.png"),
                     QStringLiteral("decals/tall.png"), QStringLiteral("decals/wide.png")}));
    expectPicturePreviews(model);
    EXPECT_TRUE(
        model.previewData(rowOf(model, QStringLiteral("decals/broken.png"))).image.isNull());
    const DecalListModel::PreviewData missing =
        model.previewData(rowOf(model, QStringLiteral("decals/missing.png")));
    EXPECT_EQ(missing.title, QStringLiteral("decals/missing.png"));
    EXPECT_FALSE(missing.placeholder);
    EXPECT_TRUE(missing.image.isNull());
}

TEST_F(DecalListModelTest, AnSvgPictureIsListedWithoutAPicture)
{
    const ExampleDesign example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument& document = example.document();
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        static_cast<void>(document.getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>(picture.name, picture.bytes)));
    }
    const AppearanceSection section(componentNamed(document, "Nose cone"));
    const DecalListModel    model(document, section.selection(), Side::OUTSIDE, nullptr);
    EXPECT_FALSE(
        model.previewData(rowOf(model, QStringLiteral("decals/BodyStripe.png"))).image.isNull());
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        const DecalListModel::PreviewData data =
            model.previewData(rowOf(model, QString::fromStdString(picture.name)));
        EXPECT_EQ(data.title.toStdString(), picture.name);
        EXPECT_FALSE(data.placeholder) << picture.name;
        EXPECT_TRUE(data.image.isNull()) << picture.name;
    }
}

TEST_F(DecalListModelTest, PreviewSizeScalesDownToTheBoundAndRoundsEachSide)
{
    EXPECT_EQ(DecalListModel::previewSize({48, 32}), QSize(48, 32));
    EXPECT_EQ(DecalListModel::previewSize({140, 140}), QSize(140, 140));
    EXPECT_EQ(DecalListModel::previewSize({300, 200}), QSize(140, 93));
    EXPECT_EQ(DecalListModel::previewSize({40, 160}), QSize(35, 140));
    // 1000 x 3: 140 x 0.42, at least 1.
    EXPECT_EQ(DecalListModel::previewSize({1000, 3}), QSize(140, 1));
    // 280 x 3: 140 x 1.5, rounded up as Math.round().
    EXPECT_EQ(DecalListModel::previewSize({280, 3}), QSize(140, 2));
    EXPECT_THROW(static_cast<void>(DecalListModel::previewSize({0, 10})), BugError);
}

TEST_F(DecalListModelTest, PreviewIsReadAgainAfterAChangeOfTheDocument)
{
    // Java: every change of the document clears the caches.
    const ExampleDesign     example(ExampleDesign::kSimpleModelRocket);
    OpenRocketDocument&     document = example.document();
    RocketComponent&        nose     = componentNamed(document, "Nose cone");
    const AppearanceSection section(componentNamed(document, "Body tube"));
    const DecalListModel    model(document, section.selection(), Side::OUTSIDE, nullptr);
    EXPECT_EQ(model.previewData(1).usage.size(), 1);
    nose.setAppearance(componentNamed(document, "Body tube").getAppearance());
    EXPECT_EQ(model.previewData(1).usage, (QStringList{QStringLiteral("Nose cone (outside)"),
                                                       QStringLiteral("Body tube (outside)")}));
}

}  // namespace

}  // namespace QtRocket::Gui
