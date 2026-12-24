#include "pinnote/services/NoteService.h"

#include "pinnote/database/DatabaseError.h"
#include "pinnote/tags/TagRegistry.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace pinnote;

class TestNoteService : public QObject
{
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void createsAndFindsNote();
    void reportsCreatedSignal();
    void updatesNoteAndSignals();
    void deletesNoteAndSignals();
    void searchesNotes();
    void survivesReopenThroughService();
    void reportsErrorForUnknownNote();
    void appliesEveryTag();
    void rejectsUnknownTag();
    void changesTextAndTagOnly();
    void changesTextAndTagInOneCall();
    void reportsStorageErrorsInsteadOfEmptyResults();
    void pinsAndUnpins();

  private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteService> m_service;
};

void TestNoteService::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_service = std::make_unique<NoteService>(m_dir->path() + QStringLiteral("/notes.db"));
}

void TestNoteService::cleanup()
{
    m_service.reset();
    m_dir.reset();
}

void TestNoteService::createsAndFindsNote()
{
    const Note created = m_service->createNote(QStringLiteral("Hello PinNote"));
    QVERIFY(created.id > 0);
    QCOMPARE(created.body, QStringLiteral("Hello PinNote"));

    const auto stored = m_service->note(created.id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, QStringLiteral("Hello PinNote"));
    QCOMPARE(m_service->noteCount(), 1);
    QVERIFY(!m_service->hasError());
}

void TestNoteService::reportsCreatedSignal()
{
    QSignalSpy spy(m_service.get(), &NoteService::noteCreated);
    m_service->createNote(QStringLiteral("Signal check"));
    QCOMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(0).toLongLong() > 0);
}

void TestNoteService::updatesNoteAndSignals()
{
    Note note = m_service->createNote(QStringLiteral("Draft"));
    QSignalSpy spy(m_service.get(), &NoteService::noteUpdated);

    note.body = QStringLiteral("Finished text");
    note.tag = QStringLiteral("purple");
    QVERIFY(m_service->updateNote(note));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(m_service->note(note.id)->body, QStringLiteral("Finished text"));
    QCOMPARE(m_service->note(note.id)->tag, QStringLiteral("purple"));
}

void TestNoteService::deletesNoteAndSignals()
{
    const Note note = m_service->createNote(QStringLiteral("Throw away"));
    QSignalSpy spy(m_service.get(), &NoteService::noteRemoved);

    QVERIFY(m_service->deleteNote(note.id));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(m_service->noteCount(), 0);
}

void TestNoteService::searchesNotes()
{
    m_service->createNote(QStringLiteral("apples"));
    m_service->createNote(QStringLiteral("oranges"));
    QCOMPARE(m_service->searchNotes(QStringLiteral("app")).size(), 1);
    QCOMPARE(m_service->searchNotes(QStringLiteral("")).size(), 2);
}

void TestNoteService::survivesReopenThroughService()
{
    const Note note = m_service->createNote(QStringLiteral("Persist me"), QStringLiteral("blue"));
    m_service.reset();

    m_service = std::make_unique<NoteService>(m_dir->path() + QStringLiteral("/notes.db"));
    const auto stored = m_service->note(note.id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->body, QStringLiteral("Persist me"));
    QCOMPARE(stored->tag, QStringLiteral("blue"));
}

void TestNoteService::reportsErrorForUnknownNote()
{
    Note ghost;
    ghost.id = 7777;
    ghost.body = QStringLiteral("missing");
    QVERIFY(!m_service->updateNote(ghost));
    QVERIFY(m_service->hasError());
    QVERIFY(!m_service->lastError().isEmpty());
}

void TestNoteService::appliesEveryTag()
{
    for (const QString& tag : tags::ids()) {
        const Note created = m_service->createNote(QStringLiteral("tag %1").arg(tag), tag);
        QVERIFY(created.id > 0);
        QCOMPARE(created.tag, tag);
        QCOMPARE(m_service->note(created.id)->tag, tag);
    }
    QCOMPARE(m_service->noteCount(), tags::ids().size());

    // An empty tag means the default tag.
    QCOMPARE(m_service->createNote(QStringLiteral("default")).tag, tags::defaultId());
}

void TestNoteService::rejectsUnknownTag()
{
    QSignalSpy errors(m_service.get(), &NoteService::errorOccurred);
    const Note failed = m_service->createNote(QStringLiteral("x"), QStringLiteral("0121"));
    QCOMPARE(failed.id, -1);
    QCOMPARE(errors.count(), 1);
    QCOMPARE(m_service->lastError(),
             QStringLiteral("Unknown tag '0121'. Available tags: red, orange, yellow, green, "
                            "blue, purple, gray."));
    QCOMPARE(m_service->noteCount(), 0);

    const Note stored = m_service->createNote(QStringLiteral("kept"), QStringLiteral("green"));
    QVERIFY(!m_service->setNoteTag(stored.id, QStringLiteral("pink")));
    QCOMPARE(m_service->note(stored.id)->tag, QStringLiteral("green"));
}

void TestNoteService::changesTextAndTagOnly()
{
    const Note created = m_service->createNote(QStringLiteral("original"), QStringLiteral("gray"));

    QVERIFY(m_service->setNoteText(created.id, QStringLiteral("changed")));
    QCOMPARE(m_service->note(created.id)->body, QStringLiteral("changed"));
    QCOMPARE(m_service->note(created.id)->tag, QStringLiteral("gray"));

    QVERIFY(m_service->setNoteTag(created.id, QStringLiteral("red")));
    QCOMPARE(m_service->note(created.id)->body, QStringLiteral("changed"));
    QCOMPARE(m_service->note(created.id)->tag, QStringLiteral("red"));

    QVERIFY(!m_service->setNoteText(999, QStringLiteral("nowhere")));
    QVERIFY(m_service->hasError());
}

void TestNoteService::changesTextAndTagInOneCall()
{
    const Note created = m_service->createNote(QStringLiteral("before"), QStringLiteral("gray"));

    QVERIFY(m_service->changeNote(created.id, QStringLiteral("after"), QStringLiteral("blue")));
    QCOMPARE(m_service->note(created.id)->body, QStringLiteral("after"));
    QCOMPARE(m_service->note(created.id)->tag, QStringLiteral("blue"));
    QVERIFY(!m_service->hasError());

    // An unknown tag rejects the whole request, so the text stays too.
    QVERIFY(!m_service->changeNote(created.id, QStringLiteral("lost"), QStringLiteral("pink")));
    QVERIFY(m_service->hasError());
    QCOMPARE(m_service->note(created.id)->body, QStringLiteral("after"));
    QCOMPARE(m_service->note(created.id)->tag, QStringLiteral("blue"));

    QVERIFY(!m_service->changeNote(9999, QStringLiteral("nowhere")));
    QVERIFY(m_service->hasError());
}

void TestNoteService::reportsStorageErrorsInsteadOfEmptyResults()
{
    // An empty database is not an error.
    QVERIFY(m_service->notes().isEmpty());
    QCOMPARE(m_service->noteCount(), 0);
    QVERIFY(m_service->searchNotes(QStringLiteral("nothing")).isEmpty());
    QVERIFY(!m_service->hasError());

    // A database that cannot be opened fails loudly at construction.
    QVERIFY_EXCEPTION_THROWN(NoteService(QStringLiteral("/dev/null/pinnote/notes.db")),
                             DatabaseError);
}

void TestNoteService::pinsAndUnpins()
{
    const Note note = m_service->createNote(QStringLiteral("pin me"));
    QSignalSpy spy(m_service.get(), &NoteService::noteUpdated);

    QVERIFY(m_service->setNotePinned(note.id, true));
    QVERIFY(m_service->note(note.id)->pinned);
    QCOMPARE(spy.count(), 1);

    QVERIFY(m_service->setNotePinned(note.id, false));
    QVERIFY(!m_service->note(note.id)->pinned);

    QVERIFY(!m_service->setNotePinned(4242, true));
    QVERIFY(m_service->hasError());
}

QTEST_GUILESS_MAIN(TestNoteService)

#include "test_note_service.moc"
