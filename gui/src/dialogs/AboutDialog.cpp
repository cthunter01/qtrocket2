#include "QtRocket/gui/dialogs/AboutDialog.h"

#include <QApplication>
#include <QBoxLayout>
#include <QChar>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QSizePolicy>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"

namespace QtRocket::Gui
{

namespace
{

/// AboutDialog.java's CREDITS from its developers on (lines 33-48: "OpenRocket has been developed
/// by:" and the list), as HTML lines. Names, not translated.
constexpr const char16_t* kOpenRocketDevelopers =
    u"<font size=\"+1\"><b>OpenRocket has been developed by:</b></font><br>"
    u"<br>"
    u"Sampo Niskanen (main developer)<br>"
    u"Doug Pedrick (RockSim file format, printing)<br>"
    u"Kevin Ruland (Android version)<br>"
    u"Bill Kuker (3D visualization)<br>"
    u"Boris du Reau (internationalization, translation lead)<br>"
    u"Richard Graham (geodetic computations)<br>"
    u"Jason Blood (finset import)<br>"
    u"Daniel Williams (pod support, maintainer)<br>"
    u"Joe Pfeiffer (maintainer)<br>"
    u"Billy Olsen (maintainer)<br>"
    u"Sibo Van Gool (RASAero file format, 3D OBJ export, dark theme, maintainer)<br>"
    u"Justin Hanney (maintainer)<br>"
    u"Neil Weinstock (tester, icons, forum support)<br>"
    u"H. Craig Miller (tester)<br>";

/// What QtRocket contains and ships, as NOTICE names it, in AboutDialog.java's form ("<name>
/// (<address>)": its href(url, true, true) without the link). Qt's line, BuildInfo::qtCredit(), is
/// the first of the libraries, which these lines follow.
constexpr const char16_t* kQtRocketCredits =
    u"rocketplot (https://github.com/cthunter01/rocketplot)<br>"
    u"pugixml (https://pugixml.org)<br>"
    u"minizip-ng (https://github.com/zlib-ng/minizip-ng)<br>"
    u"zlib-ng (https://github.com/zlib-ng/zlib-ng)<br>"
    u"SQLite (https://sqlite.org)<br>"
    u"fast_float (https://github.com/fastfloat/fast_float)<br>"
    u"<br>"
    u"<b>QtRocket contains the following icons:</b><br>"
    u"<br>"
    u"OpenRocket's icons (https://openrocket.info)<br>"
    u"Lucide Icons (https://lucide.dev)<br>"
    u"Feather (https://feathericons.com)<br>"
    u"famfamfam Silk (http://www.famfamfam.com/lab/icons/silk/)<br>"
    u"<br>"
    u"<b>QtRocket gratefully acknowledges our use of the following databases:</b><br>"
    u"<br>"
    u"Rocket Motor Data (https://www.thrustcurve.org)<br>"
    u"Enhanced components database for OpenRocket "
    u"(https://github.com/openrocket/openrocket-database)";

}  // namespace

AboutDialog::AboutDialog(QWidget* parent)
  : QDialog(parent),
    m_logo(makeChild<QLabel>(this)),
    m_name(makeChild<StyledLabel>(this, BuildInfo::applicationName(), kNameSize)),
    m_version(makeChild<StyledLabel>(
        this,
        //: AboutDialog.lbl.version
        tr("Version").trimmed() + QLatin1Char(' ') + BuildInfo::applicationVersion(),
        kVersionSize)),
    m_copyright(makeChild<StyledLabel>(this, BuildInfo::copyrightText())),
    m_credits(makeChild<DescriptionArea>(this, kCreditsRows)),
    //: button.close
    m_close(makeChild<QPushButton>(this, tr("Close")))
{
    setObjectName(QStringLiteral("aboutDialog"));
    // "OpenRocket " + version: not translated.
    setWindowTitle(BuildInfo::versionText());
    // new JDialog(parent, true): modal to the application.
    setWindowModality(Qt::ApplicationModal);

    m_logo->setObjectName(QStringLiteral("logoLabel"));
    m_logo->setPixmap(Icons::applicationLogo());
    m_name->setObjectName(QStringLiteral("nameLabel"));
    m_version->setObjectName(QStringLiteral("versionLabel"));
    m_copyright->setObjectName(QStringLiteral("copyrightLabel"));
    m_credits->setObjectName(QStringLiteral("info"));
    m_close->setObjectName(QStringLiteral("close"));

    // The credits: info.setText(CREDITS); info.setTextFont(Label.font). Selectable, by the mouse
    // and the keys (Ctrl+A), as Swing's editor pane; nothing in them is a link.
    m_credits->setTextFont(QApplication::font("QLabel"));
    m_credits->setDescription(creditsText());
    m_credits->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    // "width 10px, height 250lp, pushy, grow": the column above decides the width.
    m_credits->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    m_credits->setMinimumSize(kCreditsMinimumWidth, kCreditsHeight);

    // MigLayout("fill"): the logo ("top") and the column ("grow, pushx"), the credits below them
    // ("newline, ..., spanx, wrap para"), Close at the right ("spanx, right").
    auto* content = makeChild<QVBoxLayout>(this);
    content->setSpacing(0);
    auto* top = makeChild<QWidget>(this);
    top->setObjectName(QStringLiteral("topPanel"));
    auto* topLayout = makeChild<QHBoxLayout>(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->addWidget(m_logo, 0, Qt::AlignTop);
    // The version and copyright panel (Java's "sub", MigLayout("fill")): each line centred ("ax
    // 50%"), the gaps after them "para", "rel" and "para".
    auto* sub = makeChild<QWidget>(top);
    sub->setObjectName(QStringLiteral("versionPanel"));
    auto* column = makeChild<QVBoxLayout>(sub);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(m_name, 0, Qt::AlignHCenter);
    column->addSpacing(kParagraphGap);
    column->addWidget(m_version, 0, Qt::AlignHCenter);
    column->addSpacing(kRelatedGap);
    column->addWidget(m_copyright, 0, Qt::AlignHCenter);
    column->addSpacing(kParagraphGap);
    column->addStretch(1);
    topLayout->addWidget(sub, 1);
    content->addWidget(top);
    content->addSpacing(kRelatedGap);
    content->addWidget(m_credits, 1);
    content->addSpacing(kParagraphGap);
    content->addWidget(m_close, 0, Qt::AlignRight);

    // GUIUtil.setDisposableDialogOptions(this, close): Close the default button, Escape closes.
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::reject);

    // pack(): the layout's sizes first (an offscreen window shown with them unset warns).
    content->activate();
    resize(sizeHint());
}

void AboutDialog::showDialog(QWidget* parent)
{
    // new AboutDialog(parent).setVisible(true), made for the call so that a window closed while it
    // is open takes it along.
    ModalDialog<AboutDialog> dialog(parent);
    dialog.exec();
}

QString AboutDialog::creditsText()
{
    // AboutDialog.java's CREDITS: "<html><center>" ... "</center></html>".
    return QStringLiteral("<center><font size=\"+1\"><b>") +
           BuildInfo::openRocketCredit().toHtmlEscaped() + QStringLiteral("</b></font><br><br>") +
           signingText().toHtmlEscaped() + QStringLiteral("<br><br>") +
           QString::fromUtf16(kOpenRocketDevelopers) + QStringLiteral("<br>") +
           QStringLiteral("<b>QtRocket utilizes the following libraries:</b><br><br>") +
           BuildInfo::qtCredit().toHtmlEscaped() + QStringLiteral("<br>") +
           QString::fromUtf16(kQtRocketCredits) + QStringLiteral("</center>");
}

QString AboutDialog::signingText()
{
    //: Not in OpenRocket (AboutDialog.java): QtRocket's packages are not code-signed. %1 is the
    //: address of QtRocket's release page
    return tr("QtRocket is not code-signed, so Windows and macOS ask before a new version starts "
              "for the first time. Get QtRocket only from %1.")
        .arg(BuildInfo::releasePageAddress());
}

}  // namespace QtRocket::Gui
