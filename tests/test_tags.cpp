#include "pinnote/tags/TagRegistry.h"

#include <QColor>
#include <QtTest>

using namespace pinnote;

class TestTags : public QObject
{
    Q_OBJECT

  private slots:
    void listsEveryTagInOrder();
    void exposesTheDefaultTag();
    void findsOnlyKnownTags();
    void buildsTheAvailableTagList();
    void mapsLegacyColors();
    void providesColorsForBothThemes();
    void keepsEveryTagDistinct();
};

void TestTags::listsEveryTagInOrder()
{
    QCOMPARE(tags::ids(),
             QStringList({QStringLiteral("red"), QStringLiteral("orange"), QStringLiteral("yellow"),
                          QStringLiteral("green"), QStringLiteral("blue"), QStringLiteral("purple"),
                          QStringLiteral("gray")}));
    QCOMPARE(tags::all().size(), 7);

    for (const tags::TagDefinition& tag : tags::all()) {
        QVERIFY(!tag.id.isEmpty());
        QVERIFY(!tag.displayName.isEmpty());
        QVERIFY(!tag.lightBackground.isEmpty());
        QVERIFY(!tag.lightForeground.isEmpty());
        QVERIFY(!tag.darkBackground.isEmpty());
        QVERIFY(!tag.darkForeground.isEmpty());
        QVERIFY(!tag.swatch.isEmpty());
        QVERIFY(!tag.legacyColor.isEmpty());
    }
}

void TestTags::exposesTheDefaultTag()
{
    QCOMPARE(tags::defaultId(), QStringLiteral("yellow"));
    QCOMPARE(tags::defaultTag().id, QStringLiteral("yellow"));
    QVERIFY(tags::defaultTag().displayName == QStringLiteral("Yellow"));
}

void TestTags::findsOnlyKnownTags()
{
    QVERIFY(tags::exists(QStringLiteral("red")));
    QVERIFY(tags::exists(QStringLiteral("gray")));
    QVERIFY(!tags::exists(QStringLiteral("Red")));
    QVERIFY(!tags::exists(QStringLiteral("0121")));
    QVERIFY(!tags::exists(QString()));

    QVERIFY(tags::find(QStringLiteral("blue")).has_value());
    QCOMPARE(tags::find(QStringLiteral("blue"))->id, QStringLiteral("blue"));
    QVERIFY(!tags::find(QStringLiteral("chartreuse")).has_value());

    // Unknown ids are shown raw instead of being replaced by the default.
    QCOMPARE(tags::displayName(QStringLiteral("chartreuse")), QStringLiteral("chartreuse"));
    QCOMPARE(tags::displayName(QStringLiteral("purple")), QStringLiteral("Purple"));
}

void TestTags::buildsTheAvailableTagList()
{
    QCOMPARE(tags::availableTagList(),
             QStringLiteral("red, orange, yellow, green, blue, purple, gray"));
}

void TestTags::mapsLegacyColors()
{
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("yellow")), QStringLiteral("yellow"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("peach")), QStringLiteral("orange"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("mint")), QStringLiteral("green"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("sky")), QStringLiteral("blue"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("lilac")), QStringLiteral("purple"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("rose")), QStringLiteral("red"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("gray")), QStringLiteral("gray"));
    QCOMPARE(tags::tagForLegacyColor(QStringLiteral("chartreuse")), tags::defaultId());

    QCOMPARE(tags::legacyColorFor(QStringLiteral("red")), QStringLiteral("rose"));
    QCOMPARE(tags::legacyColorFor(QStringLiteral("yellow")), QStringLiteral("yellow"));
    QCOMPARE(tags::legacyColorFor(QStringLiteral("chartreuse")), QStringLiteral("yellow"));
}

void TestTags::providesColorsForBothThemes()
{
    for (const QString& id : tags::ids()) {
        QVERIFY(QColor(tags::background(id, false)).isValid());
        QVERIFY(QColor(tags::foreground(id, false)).isValid());
        QVERIFY(QColor(tags::background(id, true)).isValid());
        QVERIFY(QColor(tags::foreground(id, true)).isValid());
        QVERIFY(QColor(tags::swatch(id)).isValid());
    }

    // Unknown tags use the default palette instead of an invalid color.
    QCOMPARE(tags::background(QStringLiteral("chartreuse"), false),
             tags::background(tags::defaultId(), false));
}

void TestTags::keepsEveryTagDistinct()
{
    QSet<QString> ids;
    QSet<QString> swatches;
    QSet<QString> legacy;
    for (const tags::TagDefinition& tag : tags::all()) {
        ids.insert(tag.id);
        swatches.insert(tag.swatch);
        legacy.insert(tag.legacyColor);
    }
    QCOMPARE(ids.size(), tags::all().size());
    QCOMPARE(swatches.size(), tags::all().size());
    QCOMPARE(legacy.size(), tags::all().size());
}

QTEST_GUILESS_MAIN(TestTags)

#include "test_tags.moc"
