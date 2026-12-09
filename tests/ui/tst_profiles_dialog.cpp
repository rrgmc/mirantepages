// Tests ProfilesDialog: the list with the default marked, and Add…,
// Rename…, Settings…, Delete…, Set as Default and Clear Data… with answers from the
// test. value() keeps the workspace's other fields.
#include "ui/ProfilesDialog.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTest>
#include <QUuid>

using namespace mirantepages;

namespace {

Profile profile(const QString &id, const QString &name)
{
    Profile p;
    p.id = id;
    p.name = name;
    return p;
}

WorkspaceInfo workspace()
{
    WorkspaceInfo info;
    info.id = QStringLiteral("ws-1");
    info.name = QStringLiteral("Mine");
    info.profiles = {profile(QStringLiteral("pr-default"), QStringLiteral("Default")),
                     profile(QStringLiteral("pr-work"), QStringLiteral("Work")),
                     profile(QStringLiteral("pr-bank"), QStringLiteral("Bank"))};
    info.defaultProfile = QStringLiteral("pr-default");
    info.otherProfiles = QJsonArray{QStringLiteral("not an object")};
    info.extra = QJsonObject{{QStringLiteral("future"), QStringLiteral("kept")}};
    return info;
}

QStringList listTexts(const ProfilesDialog &dialog)
{
    const auto *list = dialog.findChild<QListWidget *>(QStringLiteral("profiles"));
    QStringList texts;
    for (int i = 0; list && i < list->count(); ++i)
        texts << list->item(i)->text();
    return texts;
}

QStringList ids(const WorkspaceInfo &info)
{
    QStringList result;
    for (const Profile &p : info.profiles)
        result << p.id;
    return result;
}

QString message(const ProfilesDialog &dialog)
{
    const auto *label = dialog.findChild<QLabel *>(QStringLiteral("message"));
    return label && !label->isHidden() ? label->text() : QString();
}

} // namespace

class TestProfilesDialog : public QObject {
    Q_OBJECT
private slots:
    void listsWithDefault()
    {
        ProfilesDialog dialog(workspace());
        QCOMPARE(listTexts(dialog),
                 (QStringList{QStringLiteral("Default (default)"), QStringLiteral("Work"), QStringLiteral("Bank")}));
        QCOMPARE(dialog.value(), workspace());
        QVERIFY(dialog.removedProfiles().isEmpty());
        for (const char *name : {"add", "rename", "settings", "delete", "setDefault", "clearData"})
            QVERIFY(dialog.findChild<QPushButton *>(QString::fromLatin1(name)));
    }

    // A stored default the workspace does not list: the first is the default.
    void unlistedDefault()
    {
        WorkspaceInfo info = workspace();
        info.defaultProfile = QStringLiteral("pr-gone");
        ProfilesDialog dialog(info);
        QCOMPARE(listTexts(dialog).first(), QStringLiteral("Default (default)"));
    }

    void add()
    {
        ProfilesDialog dialog(workspace());
        QStringList currents;
        QString answer = QStringLiteral(" Home ");
        dialog.setAskName([&](const QString &, const QString &current) {
            currents << current;
            return answer;
        });
        const QString id = dialog.addProfile();
        QCOMPARE(currents, QStringList{QString()});
        QVERIFY(!QUuid::fromString(id).isNull());
        QVERIFY(!id.startsWith(QLatin1Char('{')));
        const WorkspaceInfo value = dialog.value();
        QCOMPARE(value.profiles.size(), size_t(4));
        QCOMPARE(value.profiles.back(), profile(id, QStringLiteral("Home")));
        QCOMPARE(value.defaultProfile, QStringLiteral("pr-default"));
        QCOMPARE(listTexts(dialog).last(), QStringLiteral("Home"));

        // Cancelled.
        answer.clear();
        QVERIFY(dialog.addProfile().isEmpty());
        QCOMPARE(dialog.value().profiles.size(), size_t(4));

        // A name in use, in any case, is refused with a reason.
        answer = QStringLiteral("work");
        QVERIFY(dialog.addProfile().isEmpty());
        QCOMPARE(dialog.value().profiles.size(), size_t(4));
        QVERIFY(message(dialog).contains(QStringLiteral("Work")));
    }

    void rename()
    {
        ProfilesDialog dialog(workspace());
        QString asked;
        QString answer = QStringLiteral("Office");
        dialog.setAskName([&](const QString &, const QString &current) {
            asked = current;
            return answer;
        });
        dialog.renameProfile(QStringLiteral("pr-work"));
        QCOMPARE(asked, QStringLiteral("Work"));
        QCOMPARE(dialog.value().profiles[1], profile(QStringLiteral("pr-work"), QStringLiteral("Office")));
        QCOMPARE(listTexts(dialog)[1], QStringLiteral("Office"));

        // The default keeps its mark.
        answer = QStringLiteral("Personal");
        dialog.renameProfile(QStringLiteral("pr-default"));
        QCOMPARE(listTexts(dialog)[0], QStringLiteral("Personal (default)"));

        // A name in use is refused.
        answer = QStringLiteral("BANK");
        dialog.renameProfile(QStringLiteral("pr-work"));
        QCOMPARE(dialog.value().profiles[1].name, QStringLiteral("Office"));
        QVERIFY(!message(dialog).isEmpty());

        // Cancelled, or an unknown id: nothing changes.
        answer.clear();
        dialog.renameProfile(QStringLiteral("pr-work"));
        dialog.renameProfile(QStringLiteral("pr-unknown"));
        QCOMPARE(dialog.value().profiles[1].name, QStringLiteral("Office"));
    }

    void deleteAsksFirst()
    {
        ProfilesDialog dialog(workspace());
        QStringList questions;
        bool answer = false;
        dialog.setConfirm([&](const QString &question) {
            questions << question;
            return answer;
        });

        dialog.deleteProfile(QStringLiteral("pr-work"));
        QCOMPARE(questions.size(), 1);
        QCOMPARE(questions.first(), QStringLiteral("Delete profile Work? Pages that use it will use the default "
                                                   "profile, and its logins on this computer are removed."));
        QCOMPARE(dialog.value(), workspace());
        QVERIFY(dialog.removedProfiles().isEmpty());

        answer = true;
        dialog.deleteProfile(QStringLiteral("pr-work"));
        QCOMPARE(ids(dialog.value()), (QStringList{QStringLiteral("pr-default"), QStringLiteral("pr-bank")}));
        QCOMPARE(dialog.value().defaultProfile, QStringLiteral("pr-default"));
        QCOMPARE(dialog.removedProfiles(), QStringList{QStringLiteral("pr-work")});
        QCOMPARE(dialog.value().otherProfiles, workspace().otherProfiles);
        QCOMPARE(dialog.value().extra, workspace().extra);
    }

    // Deleting the default makes the first remaining one the default; the
    // last profile cannot be deleted.
    void deleteDefaultAndLast()
    {
        ProfilesDialog dialog(workspace());
        QStringList questions;
        dialog.setConfirm([&](const QString &question) {
            questions << question;
            return true;
        });
        dialog.deleteProfile(QStringLiteral("pr-default"));
        QVERIFY(questions.last().contains(QStringLiteral("Work becomes the default profile.")));
        QCOMPARE(dialog.value().defaultProfile, QStringLiteral("pr-work"));
        QCOMPARE(listTexts(dialog), (QStringList{QStringLiteral("Work (default)"), QStringLiteral("Bank")}));

        dialog.deleteProfile(QStringLiteral("pr-bank"));
        QCOMPARE(questions.size(), 2);
        dialog.deleteProfile(QStringLiteral("pr-work"));
        QCOMPARE(questions.size(), 2);
        QCOMPARE(ids(dialog.value()), QStringList{QStringLiteral("pr-work")});
        QCOMPARE(dialog.removedProfiles(), (QStringList{QStringLiteral("pr-default"), QStringLiteral("pr-bank")}));
        QVERIFY(!dialog.findChild<QPushButton *>(QStringLiteral("delete"))->isEnabled());
    }

    // A profile added and deleted in the dialog has no logins to remove.
    void deleteAdded()
    {
        ProfilesDialog dialog(workspace());
        dialog.setAskName([](const QString &, const QString &) { return QStringLiteral("Temp"); });
        dialog.setConfirm([](const QString &) { return true; });
        const QString id = dialog.addProfile();
        dialog.deleteProfile(id);
        QCOMPARE(dialog.value(), workspace());
        QVERIFY(dialog.removedProfiles().isEmpty());
    }

    void setDefault()
    {
        ProfilesDialog dialog(workspace());
        dialog.setDefault(QStringLiteral("pr-bank"));
        QCOMPARE(dialog.value().defaultProfile, QStringLiteral("pr-bank"));
        QCOMPARE(listTexts(dialog),
                 (QStringList{QStringLiteral("Default"), QStringLiteral("Work"), QStringLiteral("Bank (default)")}));
        dialog.setDefault(QStringLiteral("pr-unknown"));
        QCOMPARE(dialog.value().defaultProfile, QStringLiteral("pr-bank"));
    }

    // Settings… changes the profile's settings, never its id or name.
    void editSettings()
    {
        ProfilesDialog dialog(workspace());
        Profile asked;
        dialog.setEditSettings([&asked](const Profile &profile) -> std::optional<Profile> {
            asked = profile;
            Profile edited = profile;
            edited.id = QStringLiteral("other-id");
            edited.name = QStringLiteral("Other name");
            edited.chromeVersion = 150;
            return edited;
        });
        dialog.editSettings(QStringLiteral("pr-work"));
        QCOMPARE(asked, profile(QStringLiteral("pr-work"), QStringLiteral("Work")));
        WorkspaceInfo expected = workspace();
        expected.profiles[1].chromeVersion = 150;
        QCOMPARE(dialog.value(), expected);

        // Cancelled, and an unknown id: nothing changes.
        dialog.setEditSettings([](const Profile &) { return std::optional<Profile>(); });
        dialog.editSettings(QStringLiteral("pr-bank"));
        dialog.editSettings(QStringLiteral("missing"));
        QCOMPARE(dialog.value(), expected);
    }

    void clearData()
    {
        ProfilesDialog dialog(workspace());
        auto *button = dialog.findChild<QPushButton *>(QStringLiteral("clearData"));
        QVERIFY(button);
        QVERIFY(!button->isEnabled());

        QStringList questions;
        bool answer = false;
        dialog.setConfirm([&](const QString &question) {
            questions << question;
            return answer;
        });
        // Without a way to clear, nothing is asked.
        dialog.clearData(QStringLiteral("pr-work"));
        QVERIFY(questions.isEmpty());

        QStringList cleared;
        dialog.setClearData([&](const QString &id) { cleared << id; });
        QVERIFY(button->isEnabled());

        dialog.clearData(QStringLiteral("pr-work"));
        QCOMPARE(questions.size(), 1);
        QVERIFY(questions.first().contains(QStringLiteral("Work")));
        QVERIFY(cleared.isEmpty());

        answer = true;
        dialog.clearData(QStringLiteral("pr-work"));
        QCOMPARE(cleared, QStringList{QStringLiteral("pr-work")});
        // It changes only this computer, not the workspace.
        QCOMPARE(dialog.value(), workspace());
        QVERIFY(dialog.removedProfiles().isEmpty());
    }
};

QTEST_MAIN(TestProfilesDialog)
#include "tst_profiles_dialog.moc"
