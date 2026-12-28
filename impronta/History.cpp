#include "History.h"
#include <sqlite3.h>
#include <stdexcept>
#include <memory>
#include <sstream>

namespace giro::impronta {
namespace {
void check(sqlite3* handle, int rc) {
    if (rc != SQLITE_OK) throw std::runtime_error(handle ? sqlite3_errmsg(handle) : "SQLite non disponibile");
}
struct Statement {
    sqlite3* db;
    sqlite3_stmt* stmt = nullptr;
    Statement(sqlite3* d, const char* sql) : db(d) {
        check(db, sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr));
    }
    ~Statement() { sqlite3_finalize(stmt); }
    void number(int i, std::int64_t v) { check(db, sqlite3_bind_int64(stmt, i, v)); }
    void text(int i, const std::string& v) { check(db, sqlite3_bind_text(stmt, i, v.c_str(), -1, SQLITE_TRANSIENT)); }
    int integer(int i) const { return sqlite3_column_int(stmt, i); }
    std::string str(int i) const {
        const auto* p = sqlite3_column_text(stmt, i);
        return p ? reinterpret_cast<const char*>(p) : "";
    }
    bool next() {
        const int rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) return true;
        if (rc != SQLITE_DONE) check(db, rc);
        check(db, sqlite3_reset(stmt));
        return false;
    }
};
}
struct Archive::Impl {
    sqlite3* handle = nullptr;
    ~Impl() { if (handle) sqlite3_close(handle); }
    void run(const char* sql) { check(handle, sqlite3_exec(handle, sql, nullptr, nullptr, nullptr)); }
};

Archive::Archive(const std::string& file) {
    auto tmp = std::make_unique<Impl>();
    const int rc = sqlite3_open(file.c_str(), &tmp->handle);
    check(tmp->handle, rc);
    tmp->run("PRAGMA foreign_keys=ON; PRAGMA secure_delete=ON;"
             "CREATE TABLE IF NOT EXISTS sessions(id INTEGER PRIMARY KEY, keyname TEXT, drill INTEGER, seconds INTEGER);"
             "CREATE TABLE IF NOT EXISTS beats(sid INTEGER REFERENCES sessions(id) ON DELETE CASCADE,"
             "pos INTEGER, chorus INTEGER, bar INTEGER, beat INTEGER, chord TEXT, midi INTEGER,"
             "ms INTEGER, timed INTEGER, PRIMARY KEY(sid,pos));");
    db = tmp.release();
}
Archive::~Archive() { delete db; }

void Archive::save(std::int64_t id, const Session& session) {
    db->run("BEGIN IMMEDIATE");
    try {
        Statement s(db->handle, "INSERT OR REPLACE INTO sessions VALUES(?,?,?,?)");
        s.number(1,id); s.text(2,session.key); s.number(3,session.drill); s.number(4,session.seconds); s.next();
        Statement n(db->handle, "INSERT INTO beats VALUES(?,?,?,?,?,?,?,?,?)");
        int pos = 0;
        for (const auto& o : session.notes) {
            n.number(1,id); n.number(2,pos++); n.number(3,o.chorus); n.number(4,o.bar); n.number(5,o.beat);
            n.text(6,o.chord); n.number(7,o.midi); n.number(8,o.offsetMs); n.number(9,o.timed); n.next();
        }
        db->run("COMMIT");
    } catch (...) {
        sqlite3_exec(db->handle, "ROLLBACK", nullptr, nullptr, nullptr);
        throw;
    }
}

History Archive::load(std::int64_t now) const {
    constexpr std::int64_t weekMs = 7LL*24*3600*1000;
    History h;
    Statement rows(db->handle, "SELECT id,keyname,drill,seconds FROM sessions WHERE id BETWEEN ? AND ? ORDER BY id");
    rows.number(1, now - 8*weekMs + 1); rows.number(2, now);
    Statement beats(db->handle, "SELECT chorus,bar,beat,chord,midi,ms,timed FROM beats WHERE sid=? ORDER BY pos");
    while (rows.next()) {
        const auto id = sqlite3_column_int64(rows.stmt,0);
        const auto index = size_t((now-id)/weekMs);
        const bool current = index == 0;
        if (rows.integer(2)) { if (current) ++h.drills; continue; }
        Session s{rows.str(1),false,rows.integer(3),{}};
        beats.number(1,id);
        while (beats.next()) s.notes.push_back({beats.integer(0),beats.integer(1),beats.integer(2),
            beats.str(3),beats.integer(4),beats.integer(5),beats.integer(6)!=0});
        if (current) { h.week.add(s); h.keys[s.key].add(s); }
        else if (index==1) h.previous.add(s);
        Stats one;
        one.add(s);
        auto& w=h.trend.at(index);
        ++w.sessions;
        w.seconds+=s.seconds;
        auto merge=[](Count& dst, const Count& src) { dst.yes+=src.yes; dst.total+=src.total; };
        merge(w.below,one.below); merge(w.above,one.above); merge(w.firstRoot,one.firstRoot);
    }
    return h;
}
void Archive::clear() { db->run("DELETE FROM sessions"); }

std::string History::describeWeeks() const {
    std::ostringstream out;
    out << "ULTIMI 7 GIORNI   ·   esercizi esclusi " << drills << "\n" << describe(week);
    if (!week.sessions) out << "\nRegistra un giro libero per iniziare il confronto.\n";
    out << "\nTONALITÀ    ·    movimenti con nota / semitono da sotto / figure diverse\n";
    for (const auto& pair : keys)
        out << pair.first << "    " << pair.second.notes << "    ·    " << pair.second.below.show()
            << "    ·    " << pair.second.figures.size() << "\n";
    out << "\n7 GIORNI PRECEDENTI\n" << describe(previous);
    out << "\n8 SETTIMANE MOBILI    ·    fondamentale sul primo / da sotto / da sopra\n";
    for (size_t i=0; i<trend.size(); ++i) {
        const auto& w=trend[i];
        out << i*7 << "–" << (i+1)*7-1 << " giorni fa    ";
        if (!w.sessions) out << "—\n";
        else out << w.sessions << " sess.   " << w.seconds/60 << " min   ·   " << w.firstRoot.show()
                 << "   ·   " << w.below.show() << "   ·   " << w.above.show() << "\n";
    }
    return out.str();
}
} // namespace giro::impronta
