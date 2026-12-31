// The question of File > Save decal images... (dialogs/ExportDecalSelectionDialog): the ports of
// OpenRocket's ExportDecalSelectionDialogTest, the dialog's texts, layout, ticks (by the keys and
// the mouse) and preview, and (ExportDecalSelectionDialogGolden) the dialog against the
// design-tab pins' walk of OpenRocket's for the example "A simple model rocket"
// (goldens/DesignTabPins.h, "decals/dialog/export-decals").

#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QDialog>
#include <QGroupBox>
#include <QIODevice>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMargins>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QScrollBar>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestTempDir.h"
#include "dialogs/DesignTabSurfaceLines.h"
#include "document/TestAttachments.h"
#include "util/SvgPictures.h"
#include "widgets/DecalTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ExportDecalSelectionDialogTest   = Gui::Test::GuiTest;
using ExportDecalSelectionDialogGolden = Gui::Test::GuiTest;
using Gui::Test::ScriptedUserPrompts;
using Decals = std::vector<std::shared_ptr<DecalImage>>;
using Lines  = std::vector<std::string>;

/// A 2 x 2 PNG image filled with @p color (the JUnit test's createPngBytes()).
[[nodiscard]] std::vector<std::byte> pngBytes(const QColor& color)
{
    QImage image(2, 2, QImage::Format_ARGB32);
    image.fill(color);
    QByteArray data;
    QBuffer    buffer(&data);
    EXPECT_TRUE(buffer.open(QIODevice::WriteOnly));
    EXPECT_TRUE(image.save(&buffer, "PNG"));
    std::vector<std::byte> bytes(static_cast<std::size_t>(data.size()));
    std::ranges::transform(data, bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
    return bytes;
}

/// A decal named @p name whose bytes are @p bytes (the JUnit test's StubDecalImage).
[[nodiscard]] std::shared_ptr<DecalImage> decalOf(std::string name, std::vector<std::byte> bytes)
{
    return std::make_shared<DecalImage>(
        std::make_shared<QtRocket::Test::MemoryAttachment>(std::move(name), std::move(bytes)));
}

/// A decal named @p name whose bytes cannot be read (an IOException in the JUnit test).
[[nodiscard]] std::shared_ptr<DecalImage> unreadableDecal(std::string name)
{
    return std::make_shared<DecalImage>(std::make_shared<QtRocket::Test::FailingAttachment>(
        std::move(name), ErrorCode::IO, "Unable to read decal"));
}

/// The decal of the decal fixture @p file (tests/data/decals) copied into @p directory, named
/// after the file (a FileSystemAttachment's image).
[[nodiscard]] std::shared_ptr<DecalImage> fixtureDecal(std::string_view               file,
                                                       const QtRocket::Test::TempDir& directory)
{
    return std::make_shared<DecalImage>(FileSystemAttachmentFactory::getFileAttachment(
        Gui::Test::copyDecalFixture(file, directory.path())));
}

/// The texts of the rows of @p dialog's list.
[[nodiscard]] QStringList rowTexts(const ExportDecalSelectionDialog& dialog)
{
    QStringList texts;
    for (int row = 0; row < dialog.decalList().count(); ++row)
    {
        texts.append(dialog.decalList().item(row)->text());
    }
    return texts;
}

/// The rows of @p dialog's list that are ticked.
[[nodiscard]] std::vector<int> tickedRows(const ExportDecalSelectionDialog& dialog)
{
    std::vector<int> rows;
    for (int row = 0; row < dialog.decalList().count(); ++row)
    {
        if (dialog.decalList().item(row)->checkState() == Qt::Checked)
        {
            rows.push_back(row);
        }
    }
    return rows;
}

/// The texts of @p dialog's buttons that Return would press (a default or an auto-default
/// button).
[[nodiscard]] QStringList defaultButtons(const ExportDecalSelectionDialog& dialog)
{
    QStringList texts;
    for (const QPushButton* button : {&dialog.selectAllButton(), &dialog.selectNoneButton(),
                                      &dialog.okButton(), &dialog.cancelButton()})
    {
        if (button->autoDefault() || button->isDefault())
        {
            texts.append(button->text());
        }
    }
    return texts;
}

TEST_F(ExportDecalSelectionDialogTest, InitializesWithAllDecalsSelectedAndShowsPreviewIcon)
{
    // Port of ExportDecalSelectionDialogTest.initializesWithAllDecalsSelectedAndShowsPreviewIcon.
    ScriptedUserPrompts               prompts;
    const std::shared_ptr<DecalImage> decal = decalOf("decals/alpha.png", pngBytes(Qt::red));
    const ExportDecalSelectionDialog  dialog({decal}, prompts);
    EXPECT_EQ(dialog.selectedDecals(), Decals{decal});
    const QLabel& preview = dialog.previewLabel();
    EXPECT_FALSE(preview.pixmap().isNull());
    // Java: the label's text is null.
    EXPECT_TRUE(preview.text().isEmpty());
}

TEST_F(ExportDecalSelectionDialogTest, PreviewFallsBackWhenImageBytesCannotBeRead)
{
    // Port of ExportDecalSelectionDialogTest.previewFallsBackWhenImageBytesCannotBeRead (the
    // JUnit test's translator gives the key, "ExportDecalSelectionDialog.preview.unavailable":
    // here its text).
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog({unreadableDecal("decals/broken.png")}, prompts);
    const QLabel&                    preview = dialog.previewLabel();
    EXPECT_TRUE(preview.pixmap().isNull());
    EXPECT_TRUE(preview.text().contains(QStringLiteral("Preview unavailable.")));
}

TEST_F(ExportDecalSelectionDialogTest, AnSvgPictureHasNoPreviewButIsOffered)
{
    ScriptedUserPrompts prompts;
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        const std::shared_ptr<DecalImage> decal = decalOf(picture.name, picture.bytes);
        const ExportDecalSelectionDialog  dialog({decal}, prompts);
        EXPECT_TRUE(dialog.previewLabel().pixmap().isNull()) << picture.name;
        EXPECT_EQ(dialog.previewLabel().text(), QStringLiteral("Preview unavailable."))
            << picture.name;
        EXPECT_EQ(dialog.selectedDecals(), Decals{decal}) << picture.name;
    }
}

TEST_F(ExportDecalSelectionDialogTest, SelectNoneAndSelectAllButtonsUpdateTheSelectionModel)
{
    // Port of ExportDecalSelectionDialogTest.selectNoneAndSelectAllButtonsUpdateTheSelectionModel
    // (its buttons found by their keys' texts).
    ScriptedUserPrompts              prompts;
    const Decals                     decals{decalOf("decals/alpha.png", pngBytes(Qt::blue)),
                                            decalOf("decals/beta.png", pngBytes(Qt::green))};
    const ExportDecalSelectionDialog dialog(decals, prompts);
    QPushButton&                     selectNone = dialog.selectNoneButton();
    QPushButton&                     selectAll  = dialog.selectAllButton();
    EXPECT_EQ(selectNone.text(), QStringLiteral("Select none"));
    EXPECT_EQ(selectAll.text(), QStringLiteral("Select all"));

    selectNone.click();
    EXPECT_TRUE(dialog.selectedDecals().empty());

    selectAll.click();
    EXPECT_EQ(dialog.selectedDecals(), decals);
}

TEST_F(ExportDecalSelectionDialogTest, ShowsJavasTextsAndTicksEveryDecal)
{
    // initComponents(): the title, the instructions, the file names, all ticked, the first row
    // selected, the preview's panel, the buttons; modal to the application.
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog(
        {decalOf("decals/alpha.png", pngBytes(Qt::red)), decalOf("beta.png", pngBytes(Qt::blue))},
        prompts);
    EXPECT_EQ(dialog.objectName(), QStringLiteral("exportDecalSelectionDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Select decals"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.instructionsLabel().text(),
              QStringLiteral("Choose which decals to export and click OK."));
    EXPECT_EQ(rowTexts(dialog),
              (QStringList{QStringLiteral("alpha.png"), QStringLiteral("beta.png")}));
    EXPECT_EQ(tickedRows(dialog), (std::vector<int>{0, 1}));
    EXPECT_EQ(dialog.decalList().currentRow(), 0);
    EXPECT_EQ(dialog.decalList().selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(dialog.previewPanel().title(), QStringLiteral("Preview"));
    EXPECT_EQ(dialog.okButton().text(), QStringLiteral("OK"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_FALSE(dialog.isApproved());
    // Java's field and variable names.
    EXPECT_EQ(dialog.decalList().objectName(), QStringLiteral("decalList"));
    EXPECT_EQ(dialog.previewLabel().objectName(), QStringLiteral("previewLabel"));
    EXPECT_EQ(dialog.selectAllButton().objectName(), QStringLiteral("selectAll"));
    EXPECT_EQ(dialog.selectNoneButton().objectName(), QStringLiteral("selectNone"));
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancelButton"));
    // No default button: Return presses none.
    EXPECT_EQ(defaultButtons(dialog), QStringList{});
}

TEST_F(ExportDecalSelectionDialogTest, LaysTheListAndThePreviewOutBetweenTheTextAndTheButtons)
{
    // BorderLayout(10, 10) inside 10; the list 350 x 200 at least, the preview 200 x 200 10 to its
    // right; pack() and not resizable.
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog({decalOf("decals/alpha.png", pngBytes(Qt::red))},
                                            prompts);
    ASSERT_NE(dialog.layout(), nullptr);
    dialog.layout()->activate();
    EXPECT_EQ(dialog.layout()->contentsMargins(),
              QMargins(ExportDecalSelectionDialog::kGap, ExportDecalSelectionDialog::kGap,
                       ExportDecalSelectionDialog::kGap, ExportDecalSelectionDialog::kGap));
    EXPECT_EQ(dialog.layout()->spacing(), ExportDecalSelectionDialog::kGap);
    EXPECT_EQ(dialog.layout()->sizeConstraint(), QLayout::SetFixedSize);
    EXPECT_EQ(dialog.previewLabel().size(), QSize(200, 200));
    EXPECT_EQ(dialog.previewLabel().alignment(), Qt::AlignCenter);
    const QWidget* const center = dialog.decalList().parentWidget();
    ASSERT_NE(center, nullptr);
    ASSERT_NE(center->layout(), nullptr);
    center->layout()->activate();
    EXPECT_GE(dialog.decalList().width(), ExportDecalSelectionDialog::kListWidth);
    EXPECT_GE(dialog.decalList().height(), ExportDecalSelectionDialog::kListHeight);
    EXPECT_EQ(dialog.previewPanel().parentWidget(), center);
    EXPECT_EQ(dialog.previewPanel().geometry().left() - dialog.decalList().geometry().right() - 1,
              ExportDecalSelectionDialog::kGap);
    // Select all and Select none on the left, 5 apart; OK and Cancel on the right.
    const QWidget* const bottom = dialog.okButton().parentWidget();
    ASSERT_NE(bottom, nullptr);
    ASSERT_NE(bottom->layout(), nullptr);
    bottom->layout()->activate();
    EXPECT_EQ(dialog.selectNoneButton().geometry().left() -
                  dialog.selectAllButton().geometry().right() - 1,
              ExportDecalSelectionDialog::kButtonGap);
    EXPECT_EQ(dialog.cancelButton().geometry().left() - dialog.okButton().geometry().right() - 1,
              ExportDecalSelectionDialog::kButtonGap);
    EXPECT_LT(dialog.selectNoneButton().geometry().right(), dialog.okButton().geometry().left());
}

TEST_F(ExportDecalSelectionDialogTest, ADecalTickedAgainGoesLast)
{
    // Java's LinkedHashSet: the order of the ticks.
    ScriptedUserPrompts              prompts;
    const Decals                     decals{decalOf("decals/alpha.png", pngBytes(Qt::red)),
                                            decalOf("decals/beta.png", pngBytes(Qt::blue)),
                                            decalOf("decals/gamma.png", pngBytes(Qt::green))};
    const ExportDecalSelectionDialog dialog(decals, prompts);
    dialog.decalList().item(0)->setCheckState(Qt::Unchecked);
    EXPECT_EQ(dialog.selectedDecals(), (Decals{decals[1], decals[2]}));
    dialog.decalList().item(0)->setCheckState(Qt::Checked);
    EXPECT_EQ(dialog.selectedDecals(), (Decals{decals[1], decals[2], decals[0]}));
    // Select all gives the list's order again.
    dialog.selectAllButton().click();
    EXPECT_EQ(dialog.selectedDecals(), decals);
    EXPECT_EQ(tickedRows(dialog), (std::vector<int>{0, 1, 2}));
    dialog.selectNoneButton().click();
    EXPECT_EQ(tickedRows(dialog), std::vector<int>{});
    dialog.decalList().item(2)->setCheckState(Qt::Checked);
    dialog.decalList().item(1)->setCheckState(Qt::Checked);
    EXPECT_EQ(dialog.selectedDecals(), (Decals{decals[2], decals[1]}));
}

TEST_F(ExportDecalSelectionDialogTest, SpaceTicksAndUnticksTheSelectedRow)
{
    // The list's SPACE action: toggleSelection() of the selected row.
    ScriptedUserPrompts              prompts;
    const Decals                     decals{decalOf("decals/alpha.png", pngBytes(Qt::red)),
                                            decalOf("decals/beta.png", pngBytes(Qt::blue))};
    const ExportDecalSelectionDialog dialog(decals, prompts);
    dialog.decalList().setCurrentRow(1);
    QTest::keyClick(&dialog.decalList(), Qt::Key_Space);
    EXPECT_EQ(tickedRows(dialog), std::vector<int>{0});
    EXPECT_EQ(dialog.selectedDecals(), Decals{decals[0]});
    QTest::keyClick(&dialog.decalList(), Qt::Key_Space);
    EXPECT_EQ(dialog.selectedDecals(), (Decals{decals[0], decals[1]}));
}

TEST_F(ExportDecalSelectionDialogTest, ThePreviewFollowsTheSelectedRow)
{
    // updatePreview(): the picture scaled to fit 200 x 200, never enlarged; no image, or none
    // selected, a text.
    const QtRocket::Test::TempDir    directory;
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog(
        {fixtureDecal("wide.png", directory), fixtureDecal("small.png", directory),
         fixtureDecal("broken.png", directory), unreadableDecal("decals/gone.png")},
        prompts);
    EXPECT_EQ(rowTexts(dialog),
              (QStringList{QStringLiteral("wide.png"), QStringLiteral("small.png"),
                           QStringLiteral("broken.png"), QStringLiteral("gone.png")}));
    // wide.png, 300 x 200: 200 x 133.
    EXPECT_EQ(dialog.previewLabel().pixmap().size(), QSize(200, 133));
    dialog.decalList().setCurrentRow(1);
    EXPECT_EQ(dialog.previewLabel().pixmap().size(), QSize(48, 32));
    EXPECT_TRUE(dialog.previewLabel().text().isEmpty());
    dialog.decalList().setCurrentRow(2);
    EXPECT_TRUE(dialog.previewLabel().pixmap().isNull());
    EXPECT_EQ(dialog.previewLabel().text(), QStringLiteral("Preview unavailable."));
    dialog.decalList().setCurrentRow(3);
    EXPECT_EQ(dialog.previewLabel().text(), QStringLiteral("Preview unavailable."));
    dialog.decalList().clearSelection();
    EXPECT_TRUE(dialog.previewLabel().pixmap().isNull());
    EXPECT_EQ(dialog.previewLabel().text(), QStringLiteral("Select a decal to see its preview."));
}

/// The centre of the check box of @p row of @p list, where the list's style draws it (the
/// delegate's SE_ItemViewItemCheckIndicator).
[[nodiscard]] QPoint checkBoxCenter(const QListWidget& list, int row)
{
    const QListWidgetItem* const item = list.item(row);
    QStyleOptionViewItem         option;
    option.initFrom(list.viewport());
    option.rect       = list.visualItemRect(item);
    option.features   = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDisplay;
    option.checkState = item->checkState();
    option.text       = item->text();
    option.displayAlignment = Qt::AlignLeft | Qt::AlignVCenter;
    option.widget           = &list;
    return list.style()
        ->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, &list)
        .center();
}

TEST_F(ExportDecalSelectionDialogTest, AClickOnACheckBoxTicksItAndSelectsItsRow)
{
    // A click on a row's check box ticks or unticks it and selects the row, whose decal the
    // preview then shows, as Java's press within 24 pixels of the row's left edge does (the JList's
    // BasicListUI handler selects the pressed row, the dialog's MouseAdapter toggles it); a click
    // elsewhere on a row selects it and keeps its tick.
    const QtRocket::Test::TempDir directory;
    ScriptedUserPrompts           prompts;
    ExportDecalSelectionDialog    dialog(
        {fixtureDecal("wide.png", directory), fixtureDecal("small.png", directory)}, prompts);
    ASSERT_NE(dialog.layout(), nullptr);
    dialog.layout()->activate();
    dialog.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&dialog));
    const QListWidget& list = dialog.decalList();
    ASSERT_EQ(list.currentRow(), 0);
    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier, checkBoxCenter(list, 1));
    EXPECT_EQ(tickedRows(dialog), std::vector<int>{0});
    EXPECT_EQ(list.currentRow(), 1);
    // small.png, 48 x 32, shown as it is.
    EXPECT_EQ(dialog.previewLabel().pixmap().size(), QSize(48, 32));
    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier, checkBoxCenter(list, 1));
    EXPECT_EQ(tickedRows(dialog), (std::vector<int>{0, 1}));
    EXPECT_EQ(list.currentRow(), 1);

    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier,
                      list.visualItemRect(list.item(0)).center());
    EXPECT_EQ(tickedRows(dialog), (std::vector<int>{0, 1}));
    EXPECT_EQ(list.currentRow(), 0);
    // wide.png, 300 x 200: 200 x 133.
    EXPECT_EQ(dialog.previewLabel().pixmap().size(), QSize(200, 133));
    dialog.close();
}

/// Twenty-four decals, more than the dialog shows at once.
[[nodiscard]] Decals manyDecals()
{
    Decals decals;
    for (int row = 0; row < 24; ++row)
    {
        decals.push_back(decalOf(std::format("decals/{:02}.png", row), pngBytes(Qt::red)));
    }
    return decals;
}

TEST_F(ExportDecalSelectionDialogTest, AClickOnACheckBoxCutOffAtTheBottomIsThatRows)
{
    constexpr int              kRow = 6;
    ScriptedUserPrompts        prompts;
    Decals                     decals = manyDecals();
    ExportDecalSelectionDialog dialog(decals, prompts);
    QListWidget&               list = dialog.decalList();
    // The rows before kRow whole, and three quarters of it.
    const int height = list.sizeHintForRow(0);
    list.setFixedHeight((kRow * height) + (height * 3 / 4) + (2 * list.frameWidth()));
    ASSERT_NE(dialog.layout(), nullptr);
    dialog.layout()->activate();
    dialog.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&dialog));
    const QRect viewport = list.viewport()->rect();
    ASSERT_FALSE(viewport.contains(list.visualItemRect(list.item(kRow))));
    ASSERT_TRUE(viewport.contains(checkBoxCenter(list, kRow)));
    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier, checkBoxCenter(list, kRow));
    EXPECT_EQ(list.verticalScrollBar()->value(), 0);
    EXPECT_EQ(list.currentRow(), kRow);
    decals.erase(decals.begin() + kRow);
    EXPECT_EQ(dialog.selectedDecals(), decals);
    dialog.close();
}

TEST_F(ExportDecalSelectionDialogTest, OkWithNoDecalTickedSaysSoAndStaysOpen)
{
    // OK: JOptionPane.showMessageDialog(dialog, ExportDecalDialog.selection.required) and return.
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog({decalOf("decals/alpha.png", pngBytes(Qt::red))},
                                            prompts);
    dialog.selectNoneButton().click();
    dialog.okButton().click();
    EXPECT_FALSE(dialog.isApproved());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    const ScriptedUserPrompts::Prompt& message = prompts.prompts().front();
    EXPECT_EQ(message.kind, ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Message"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("INFORMATION"),
                                          QStringLiteral("Select at least one decal to export.")}));

    dialog.selectAllButton().click();
    dialog.okButton().click();
    EXPECT_TRUE(dialog.isApproved());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(prompts.prompts().size(), 1U);
}

TEST_F(ExportDecalSelectionDialogTest, CancelClosesWithoutAnAnswer)
{
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog({decalOf("decals/alpha.png", pngBytes(Qt::red))},
                                            prompts);
    dialog.cancelButton().click();
    EXPECT_FALSE(dialog.isApproved());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(ExportDecalSelectionDialogTest, PreviewSizeScalesDownToTheBoundAndRoundsEachSide)
{
    // scaleToFit(image, 200, 200).
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({48, 32}), QSize(48, 32));
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({200, 200}), QSize(200, 200));
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({300, 200}), QSize(200, 133));
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({40, 160}), QSize(40, 160));
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({50, 400}), QSize(25, 200));
    // 1000 x 3: 200 x 0.6, rounded up; 2000 x 3: 200 x 0.3, at least 1.
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({1000, 3}), QSize(200, 1));
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({2000, 3}), QSize(200, 1));
    // 400 x 3: 200 x 1.5, half up as Math.round().
    EXPECT_EQ(ExportDecalSelectionDialog::previewSize({400, 3}), QSize(200, 2));
    EXPECT_THROW(static_cast<void>(ExportDecalSelectionDialog::previewSize({0, 10})), BugError);
}

/// ExportDecalSelectionDialog::fileNameOf() of a decal named @p name.
[[nodiscard]] QString decalFileName(std::string name)
{
    return ExportDecalSelectionDialog::fileNameOf(*decalOf(std::move(name), {}));
}

TEST_F(ExportDecalSelectionDialogTest, FileNameOfIsTheLastPartOfTheDecalsName)
{
    // new File(decal.getName()).getName().
    EXPECT_EQ(decalFileName("decals/BodyStripe.png"), QStringLiteral("BodyStripe.png"));
    EXPECT_EQ(decalFileName("/datafiles/textures/balsa.jpg"), QStringLiteral("balsa.jpg"));
    EXPECT_EQ(decalFileName("plain.png"), QStringLiteral("plain.png"));
    EXPECT_EQ(decalFileName("decals/a b (1).png"), QStringLiteral("a b (1).png"));
    // Java's File drops the separators that end it.
    EXPECT_EQ(decalFileName("decals/folder//"), QStringLiteral("folder"));
}

TEST_F(ExportDecalSelectionDialogTest, ANullOrRepeatedDecalIsABug)
{
    ScriptedUserPrompts               prompts;
    const std::shared_ptr<DecalImage> decal = decalOf("decals/alpha.png", pngBytes(Qt::red));
    EXPECT_THROW(ExportDecalSelectionDialog({decal, nullptr}, prompts), BugError);
    EXPECT_THROW(ExportDecalSelectionDialog({decal, decal}, prompts), BugError);
}

// ------------------------------------------------------------------------- the design-tab pins

/// The lines of @p dialog, as designTabSurfaceLines() prints the pins' walk of OpenRocket's.
[[nodiscard]] Lines dialogLines(const ExportDecalSelectionDialog& dialog)
{
    using Gui::Test::designTabEntryLine;
    std::vector<std::string> items;
    for (const QString& row : rowTexts(dialog))
    {
        items.push_back(QtStrings::toUtf8(row));
    }
    const auto text = [](const QString& shown) { return QtStrings::toUtf8(shown); };
    return {Gui::Test::designTabTitleLine(dialog),
            designTabEntryLine("", "LABEL", text(dialog.instructionsLabel().text()), {},
                               !dialog.instructionsLabel().pixmap().isNull()),
            designTabEntryLine("", "LIST", "", items, false),
            designTabEntryLine("", "BORDER", text(dialog.previewPanel().title()), {}, false),
            designTabEntryLine("  ", "LABEL", text(dialog.previewLabel().text()), {},
                               !dialog.previewLabel().pixmap().isNull()),
            designTabEntryLine("", "BUTTON", text(dialog.selectAllButton().text()), {}, false),
            designTabEntryLine("", "BUTTON", text(dialog.selectNoneButton().text()), {}, false),
            designTabEntryLine("", "BUTTON", text(dialog.okButton().text()), {}, false),
            designTabEntryLine("", "BUTTON", text(dialog.cancelButton().text()), {}, false)};
}

TEST_F(ExportDecalSelectionDialogGolden, IsOpenRocketsForTheDecalsOfTheExample)
{
    // DesignTabInventoryProbe's "decals/dialog/export-decals": File > Save decal images... of "A
    // simple model rocket" in a real BasicFrame, its two decals listed, the first one's picture.
    const Gui::Test::ExampleDesign   example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ScriptedUserPrompts              prompts;
    const ExportDecalSelectionDialog dialog(example.document().getDecalList(), prompts);
    EXPECT_EQ(dialogLines(dialog), Gui::Test::designTabSurfaceLines("decals/dialog/export-decals"));
    EXPECT_EQ(dialog.previewLabel().pixmap().size(), QSize(64, 64));
}

}  // namespace

}  // namespace QtRocket::Gui
