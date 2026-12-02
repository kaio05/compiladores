#ifndef TONTO_SEMANTIC_ANALYZER_HPP
#define TONTO_SEMANTIC_ANALYZER_HPP

#include <algorithm>
#include <cctype>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "../analisador_sintatico/ast.h"  // AST, enums e funcoes *ToString (precisa de include guard)

namespace tonto {

using std::string;
using std::vector;

using CS = ClassStereotype;
using RS = RelationStereotype;
using GM = GensetModifier;

// ============================================================================
//  Utilitarios (usam as funcoes *ToString do ast.h)
// ============================================================================
inline string stereo(CS s) { return classStereotypeToString(s); }              // "roleMixin"
inline string at(RS s) { return "@" + relStereotypeToString(s); }              // "@mediation"

inline string join(const vector<string>& v, const string& sep) {
    string r;
    for (size_t i = 0; i < v.size(); ++i) { if (i) r += sep; r += v[i]; }
    return r;
}

inline string lowerFirst(string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
    return s;
}

inline string indent(const string& text, const string& pad) {
    std::istringstream in(text);
    std::ostringstream out;
    string line;
    bool first = true;
    while (std::getline(in, line)) { if (!first) out << "\n"; out << pad << line; first = false; }
    return out.str();
}

inline string normCard(const std::optional<string>& c) {  // "[1..*]" -> "1..*"
    if (!c) return "";
    string r;
    for (char ch : *c)
        if (ch != '[' && ch != ']' && !std::isspace(static_cast<unsigned char>(ch))) r += ch;
    return r;
}

inline string bracket(const std::optional<string>& c, const string& def) {
    if (!c || c->empty()) return def;
    return ((*c)[0] == '[') ? *c : "[" + *c + "]";
}

// ---- modificadores de genset ------------------------------------------------
inline bool hasMod(const vector<GM>& m, GM x) { return std::find(m.begin(), m.end(), x) != m.end(); }

inline int modRank(GM m) {   // ordem canonica: disjoint overlapping complete incomplete
    switch (m) {
        case GM::DISJOINT:    return 0;
        case GM::OVERLAPPING: return 1;
        case GM::COMPLETE:    return 2;
        case GM::INCOMPLETE:  return 3;
        default:              return 4;
    }
}

inline vector<GM> sortMods(vector<GM> m) {
    std::stable_sort(m.begin(), m.end(), [](GM a, GM b) { return modRank(a) < modRank(b); });
    return m;
}

inline vector<GM> withMod(vector<GM> m, GM x) {
    if (!hasMod(m, x)) m.push_back(x);
    return sortMods(m);
}

inline vector<GM> withoutMod(vector<GM> m, GM x) {
    m.erase(std::remove(m.begin(), m.end(), x), m.end());
    return m;
}

inline string modsText(const vector<GM>& m) {  // "{disjoint, complete}"
    vector<string> s;
    for (GM x : sortMods(m)) s.push_back(gensetModifierToString(x));
    return "{" + join(s, ", ") + "}";
}

inline string gensetSnippet(const string& name, const vector<GM>& mods, const string& general,
                            const vector<string>& specifics) {
    std::ostringstream o;
    for (GM x : sortMods(mods)) o << gensetModifierToString(x) << " ";
    o << "genset " << name << " {\n"
      << "    general " << general << "\n"
      << "    specifics " << join(specifics, ", ") << "\n}";
    return o.str();
}

// ============================================================================
//  Relatorio unificado
// ============================================================================
enum class Level { Error, Warning };

struct Found {             // (1) padrao encontrado
    string pattern;
    int lineStart, lineEnd;
    string detail;
};

struct Issue {             // (2) erro corrigivel por coercao
    Level level;
    int line;
    string message;
    string coercion;                 // ex.: "kind -> role" (vazio se nao ha coercao)
    string fix;                      // codigo resultante da coercao
    std::function<void()> apply;     // aplica a coercao na AST (pode ser vazio)
    bool applied = false;
};

struct Incomplete {        // (3) padrao incompleto deduzido por sobrecarga
    string pattern;
    int line;
    string reason;                   // como a resolucao por operandos chegou ao padrao
    string missing;
    string deduced;
};

struct Report {
    vector<Found> found;
    vector<Issue> issues;
    vector<Incomplete> incomplete;

    bool hasErrors() const {
        return std::any_of(issues.begin(), issues.end(),
                           [](const Issue& i) { return i.level == Level::Error; });
    }

    void sortByLine() {
        std::stable_sort(found.begin(), found.end(),
                         [](const Found& a, const Found& b) { return a.lineStart < b.lineStart; });
        std::stable_sort(issues.begin(), issues.end(),
                         [](const Issue& a, const Issue& b) { return a.line < b.line; });
        std::stable_sort(incomplete.begin(), incomplete.end(),
                         [](const Incomplete& a, const Incomplete& b) { return a.line < b.line; });
    }

    void print(std::ostream& os) const {
        const string bar(72, '=');
        os << bar << "\n ANALISE SEMANTICA - PADROES DE PROJETO DE ONTOLOGIAS (TONTO)\n" << bar << "\n\n";

        os << "[1] PADROES ENCONTRADOS (" << found.size() << ")\n";
        if (found.empty()) os << "    (nenhum)\n";
        for (const auto& f : found) {
            os << "  - " << f.pattern << " pattern | linhas " << f.lineStart;
            if (f.lineEnd != f.lineStart) os << "-" << f.lineEnd;
            os << "\n      " << f.detail << "\n";
        }

        os << "\n[2] ERROS / AVISOS - CORRECAO POR COERCAO (" << issues.size() << ")\n";
        if (issues.empty()) os << "    (nenhum)\n";
        for (const auto& i : issues) {
            os << "  - " << (i.level == Level::Error ? "ERRO  " : "AVISO ") << "| linha " << i.line
               << ": " << i.message << "\n";
            if (!i.coercion.empty())
                os << "      Coercao: " << i.coercion << (i.applied ? "  [aplicada na AST]" : "") << "\n";
            if (!i.fix.empty()) os << "      Resultado esperado:\n" << indent(i.fix, "        ") << "\n";
        }

        os << "\n[3] PADROES INCOMPLETOS - DEDUCAO POR SOBRECARGA (" << incomplete.size() << ")\n";
        if (incomplete.empty()) os << "    (nenhum)\n";
        for (const auto& p : incomplete) {
            os << "  - " << p.pattern << " pattern incompleto | linha " << p.line << "\n"
               << "      Resolucao: " << p.reason << "\n"
               << "      Faltando:  " << p.missing << "\n";
            if (!p.deduced.empty()) os << "      Codigo deduzido:\n" << indent(p.deduced, "        ") << "\n";
        }
        os << "\n" << bar << "\n";
    }
};

// ============================================================================
//  Contexto: tabela de simbolos (pacote atual + imports) e relatorio
// ============================================================================
struct Context {
    PackageNode* pkg = nullptr;
    std::map<string, ClassNode*> symbols;
    vector<RelationNode*> externalRels;
    Report report;

    explicit Context(const ProgramNode& p) : pkg(p.package) {
        for (PackageNode* imp : p.imports) addPackage(imp);
        addPackage(pkg);
    }

    void addPackage(PackageNode* pk) {
        if (!pk) return;
        for (ClassNode* c : pk->classes) if (c) symbols[c->name] = c;
        for (RelationNode* r : pk->externalRelations) if (r) externalRels.push_back(r);
    }

    ClassNode* find(const string& name) const {
        auto it = symbols.find(name);
        return it == symbols.end() ? nullptr : it->second;
    }

    // true se todos os specifics existem e tem o MESMO estereotipo
    bool homogeneous(const GensetNode& g, CS& out) const {
        if (g.specifics.empty()) return false;
        bool first = true;
        for (const string& s : g.specifics) {
            const ClassNode* c = find(s);
            if (!c) return false;
            if (first) { out = c->stereotype; first = false; }
            else if (c->stereotype != out) return false;
        }
        return true;
    }

    void error(int line, const string& msg, const string& fix = "", const string& coercion = "",
               std::function<void()> apply = nullptr) {
        report.issues.push_back({Level::Error, line, msg, coercion, fix, std::move(apply)});
    }
    void warning(int line, const string& msg, const string& fix = "", const string& coercion = "",
                 std::function<void()> apply = nullptr) {
        report.issues.push_back({Level::Warning, line, msg, coercion, fix, std::move(apply)});
    }
};

// ============================================================================
//  Helpers de consulta na AST
// ============================================================================
inline bool contains(const vector<string>& v, const string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

inline bool inList(const vector<CS>& v, CS c) { return std::find(v.begin(), v.end(), c) != v.end(); }

inline bool specializes(const ClassNode& c, const string& parent) {
    return contains(c.superclasses, parent);
}

inline vector<const ClassNode*> subclassesOf(const PackageNode& pkg, const string& parent, CS kind) {
    vector<const ClassNode*> r;
    for (const ClassNode* c : pkg.classes)
        if (c && c->stereotype == kind && specializes(*c, parent)) r.push_back(c);
    return r;
}

inline vector<RelationNode*> relationsOf(const ClassNode& c, RS kind) {
    vector<RelationNode*> r;
    for (RelationNode* rel : c.internalRelations)
        if (rel && rel->stereotype == kind) r.push_back(rel);
    return r;
}

inline bool isSpecificOfAnyGenset(const PackageNode& pkg, const string& name) {
    for (const GensetNode* g : pkg.gensets)
        if (g && contains(g->specifics, name)) return true;
    return false;
}

inline bool hasMaterial(const Context& ctx, const string& a, const string& b) {
    for (const RelationNode* r : ctx.externalRels) {
        if (r->stereotype != RS::MATERIAL) continue;
        if ((r->sourceClass == a && r->targetClass == b) || (r->sourceClass == b && r->targetClass == a))
            return true;
    }
    return false;
}

inline bool relatorMediates(const Context& ctx, const string& a, const string& b) {
    for (const auto& kv : ctx.symbols) {
        const ClassNode* c = kv.second;
        if (c->stereotype != CS::RELATOR) continue;
        bool ha = false, hb = false;
        for (const RelationNode* m : relationsOf(*c, RS::MEDIATION)) {
            if (m->targetClass == a) ha = true;
            if (m->targetClass == b) hb = true;
        }
        if (ha && hb) return true;
    }
    return false;
}

// ============================================================================
//  TABELA DE ASSINATURAS (padroes baseados em genset)
//  Cada regra e uma assinatura de operandos: (parents, specific).
// ============================================================================
enum class PatternId { Subkind, Role, Phase, Relator, Mode, RoleMixin };
enum class Req { Required, Forbidden, Optional };

struct PatternRule {
    PatternId id;
    string pattern;            // nome exibido
    vector<CS> parents;        // estereotipos aceitos para o operando 'general'
    CS specific;               // estereotipo do operando 'specifics'
    Req disjoint;              // regra para 'disjoint'
    Req complete;              // regra para 'complete'
    bool requireSpecializes;   // specifics devem declarar 'specializes general'
    bool reportEmptyParent;    // reportar 'general' sem especializacoes nem genset
    bool flagSingleSpecific;   // reportar quando ha so 1 especializacao sem genset
    string suffix;             // nome do genset deduzido
    vector<GM> defMods;        // modificadores do genset deduzido
};

inline const vector<PatternRule>& genRules() {
    static const vector<PatternRule> rules = {
        {PatternId::Subkind, "Subkind", {CS::KIND, CS::SUBKIND}, CS::SUBKIND,
         Req::Required, Req::Optional, true, false, true, "Subkind", {GM::DISJOINT, GM::COMPLETE}},
        {PatternId::Role, "Role", {CS::KIND, CS::SUBKIND}, CS::ROLE,
         Req::Forbidden, Req::Optional, true, false, false, "Role", {GM::COMPLETE}},
        {PatternId::Phase, "Phase", {CS::KIND, CS::SUBKIND}, CS::PHASE,
         Req::Required, Req::Optional, true, false, true, "Phase", {GM::DISJOINT, GM::COMPLETE}},
        // RoleMixin: exemplo do enunciado traz 'disjoint complete'. Os roles NAO
        // precisam declarar 'specializes' o mixin (o genset ja faz isso).
        {PatternId::RoleMixin, "RoleMixin", {CS::ROLE_MIXIN}, CS::ROLE,
         Req::Required, Req::Required, false, true, true, "RoleMixin", {GM::DISJOINT, GM::COMPLETE}},
    };
    return rules;
}

// ============================================================================
//  SOBRECARGA: resolve(...) determina o significado do operador pelos tipos
//  (estereotipos) dos operandos.
// ============================================================================
struct Resolution {
    bool matched = false;     // algum padrao foi resolvido
    bool coerced = false;     // so casou apos coagir um operando
    PatternId pattern = PatternId::Relator;
    CS from = CS::OTHER;      // tipo original do operando coagido
    CS to = CS::OTHER;        // tipo para o qual foi coagido
};

// (1) operador 'genset': operandos = (general, specifics)
inline const PatternRule* resolve(const GensetNode& g, const Context& ctx) {
    const ClassNode* gen = ctx.find(g.general);
    CS hc = CS::OTHER;
    if (!gen || !ctx.homogeneous(g, hc)) return nullptr;
    for (const PatternRule& r : genRules())
        if (inList(r.parents, gen->stereotype) && r.specific == hc) return &r;
    return nullptr;
}

// (2) operador 'specializes': operandos = (sub, parent)
inline const PatternRule* resolve(const ClassNode& sub, const ClassNode& parent) {
    for (const PatternRule& r : genRules())
        if (r.specific == sub.stereotype && inList(r.parents, parent.stereotype)) return &r;
    return nullptr;
}

// (3) relacao interna: operandos = (classe dona, classe alvo)
inline Resolution resolve(const ClassNode& owner, const RelationNode& rel, const Context& ctx) {
    Resolution res;
    const ClassNode* t = ctx.find(rel.targetClass);
    if (!t) return res;
    CS oc = owner.stereotype, tc = t->stereotype;
    switch (rel.stereotype) {
        case RS::MEDIATION:
            if (oc == CS::RELATOR) {
                res.pattern = PatternId::Relator;
                if (tc == CS::ROLE) {
                    res.matched = true;
                } else if (tc == CS::KIND || tc == CS::SUBKIND) {
                    res.matched = res.coerced = true;   // coercao kind -> role
                    res.from = tc;
                    res.to = CS::ROLE;
                }
            }
            break;
        case RS::CHARACTERIZATION:
        case RS::EXTERNAL_DEPENDENCE:
            if (oc == CS::MODE && tc != CS::MODE) {
                res.pattern = PatternId::Mode;
                res.matched = true;
            }
            break;
        default: break;
    }
    return res;
}

// (4) relacao externa: operandos = (origem, destino)
inline Resolution resolve(const RelationNode& ext, const Context& ctx) {
    Resolution res;
    const ClassNode* a = ctx.find(ext.sourceClass);
    const ClassNode* b = ctx.find(ext.targetClass);
    if (!a || !b) return res;
    if (ext.stereotype == RS::MATERIAL && a->stereotype == CS::ROLE && b->stereotype == CS::ROLE) {
        res.pattern = PatternId::Relator;
        res.matched = true;
    }
    return res;
}

// ============================================================================
//  Verificacoes gerais (referencias indefinidas, gensets heterogeneos)
// ============================================================================
inline void checkReferences(Context& ctx) {
    if (!ctx.pkg) return;
    const PackageNode& pkg = *ctx.pkg;

    for (const GensetNode* g : pkg.gensets) {
        if (!g) continue;
        bool allDefined = true;

        if (!ctx.find(g->general))
            ctx.error(g->lineStart, "genset '" + g->name + "': classe geral '" + g->general + "' nao declarada",
                      "Declare a classe '" + g->general + "' ou corrija o nome em 'general'.");
        for (const string& s : g->specifics) {
            if (!ctx.find(s)) {
                allDefined = false;
                ctx.error(g->lineStart, "genset '" + g->name + "': specific '" + s + "' nao declarado",
                          "Declare a classe '" + s + "' ou remova-a de 'specifics'.");
            }
        }
        if (g->specifics.size() < 2)
            ctx.warning(g->lineStart, "genset '" + g->name + "' possui menos de 2 specifics",
                        "Um genset deve agrupar ao menos duas especializacoes de '" + g->general + "'.");

        // operandos de tipos diferentes: nao ha sobrecarga aplicavel
        if (allDefined && !g->specifics.empty()) {
            std::map<CS, vector<string>> groups;
            for (const string& s : g->specifics) groups[ctx.find(s)->stereotype].push_back(s);
            if (groups.size() > 1) {
                std::ostringstream fix, msg;
                fix << "Divida em gensets distintos, um por estereotipo:";
                msg << "genset '" << g->name << "' mistura estereotipos nos operandos (";
                bool first = true;
                for (const auto& kv : groups) {
                    msg << (first ? "" : ", ") << stereo(kv.first) << ": " << join(kv.second, "/");
                    first = false;
                    vector<GM> mods;
                    if (kv.first == CS::SUBKIND || kv.first == CS::PHASE) mods.push_back(GM::DISJOINT);
                    fix << "\n" << gensetSnippet(g->name + "_" + stereo(kv.first), mods, g->general, kv.second);
                }
                msg << "); nenhuma sobrecarga de 'genset' se aplica";
                ctx.error(g->lineStart, msg.str(), fix.str());
            }
        }
    }

    auto checkRel = [&](const RelationNode* r) {
        if (!r) return;
        if (!r->sourceClass.empty() && !ctx.find(r->sourceClass))
            ctx.error(r->lineStart, "relacao referencia classe de origem nao declarada: '" + r->sourceClass + "'",
                      "Declare '" + r->sourceClass + "' ou corrija o nome.");
        if (!r->targetClass.empty() && !ctx.find(r->targetClass))
            ctx.error(r->lineStart, "relacao referencia classe de destino nao declarada: '" + r->targetClass + "'",
                      "Declare '" + r->targetClass + "' ou corrija o nome.");
    };
    for (const ClassNode* c : pkg.classes) {
        if (!c) continue;
        for (const RelationNode* r : c->internalRelations) checkRel(r);
    }
    for (const RelationNode* r : pkg.externalRelations) checkRel(r);
}

// ============================================================================
//  Padroes baseados em genset: Subkind, Role, Phase, RoleMixin
// ============================================================================

// Coercao dos modificadores do genset. Os passos sao cumulativos: o resultado
// do 'disjoint' alimenta o passo do 'complete'.
//   Required: adiciona o modificador e remove o conflitante (overlapping/incomplete)
//   Forbidden: remove o modificador
inline void checkModifiers(Context& ctx, GensetNode& g, const PatternRule& r) {
    GensetNode* gp = &g;
    vector<GM> cur = g.modifiers;

    auto step = [&](Req req, GM mod, GM conflict) {
        const bool has = hasMod(cur, mod);
        const string name = gensetModifierToString(mod);
        bool add = false;
        string msg;

        if (req == Req::Required && !has) {
            add = true;
            msg = "genset '" + g.name + "' no padrao " + r.pattern + " deve ser '" + name + "'";
            if (hasMod(cur, conflict))
                msg += " (declara '" + gensetModifierToString(conflict) + "', que conflita)";
        } else if (req == Req::Forbidden && has) {
            msg = "genset '" + g.name + "' no padrao " + r.pattern + " NAO deve ser '" + name + "'";
        } else {
            return;
        }

        vector<GM> before = cur;
        cur = add ? withMod(withoutMod(cur, conflict), mod) : withoutMod(cur, mod);

        ctx.error(g.lineStart, msg, gensetSnippet(g.name, cur, g.general, g.specifics),
                  "modificadores " + modsText(before) + " -> " + modsText(cur),
                  [gp, mod, conflict, add] {
                      gp->modifiers = add ? withMod(withoutMod(gp->modifiers, conflict), mod)
                                          : withoutMod(gp->modifiers, mod);
                  });
    };

    step(r.disjoint, GM::DISJOINT, GM::OVERLAPPING);
    step(r.complete, GM::COMPLETE, GM::INCOMPLETE);
}

// Genset cuja sobrecarga foi resolvida para a regra 'r'.
inline void checkGenset(const PatternRule& r, GensetNode& g, Context& ctx) {
    ctx.report.found.push_back({r.pattern, g.lineStart, g.lineEnd,
                                "genset '" + g.name + "': " + g.general + " -> {" + join(g.specifics, ", ") + "}"});

    checkModifiers(ctx, g, r);

    if (!r.requireSpecializes) return;
    for (const string& s : g.specifics) {
        ClassNode* c = ctx.find(s);
        if (!c || specializes(*c, g.general)) continue;
        string parent = g.general;
        vector<string> after = c->superclasses;
        after.push_back(parent);
        ctx.error(c->lineStart,
                  "'" + s + "' esta no genset '" + g.name + "' mas nao declara 'specializes " + parent + "'",
                  stereo(r.specific) + " " + s + " specializes " + join(after, ", "),
                  "superclasses {" + join(c->superclasses, ", ") + "} -> {" + join(after, ", ") + "}",
                  [c, parent] { if (!contains(c->superclasses, parent)) c->superclasses.push_back(parent); });
    }
}

// Deducao: classe 'k' usada como operando 'general' em 'specializes' sem o genset completo.
inline void deduceMissing(const PatternRule& r, const ClassNode& k, const PackageNode& pkg, Context& ctx) {
    if (!inList(r.parents, k.stereotype)) return;

    vector<const ClassNode*> subs;
    for (const ClassNode* s : subclassesOf(pkg, k.name, r.specific))
        if (resolve(*s, k) == &r) subs.push_back(s);

    vector<const GensetNode*> gs;
    for (const GensetNode* g : pkg.gensets)
        if (g && g->general == k.name && resolve(*g, ctx) == &r) gs.push_back(g);

    if (subs.empty() && (!gs.empty() || !r.reportEmptyParent)) return;

    vector<string> names;
    for (const ClassNode* s : subs) names.push_back(s->name);
    const string kw = stereo(r.specific);
    const string pkw = stereo(k.stereotype);
    const string reason = names.empty()
        ? "'" + k.name + "' e " + pkw + ": como operando 'general' resolve para o padrao " + r.pattern
        : "'specializes' com operandos (" + kw + ", " + pkw + ") resolve para o padrao " + r.pattern;

    if (gs.empty()) {
        string gname = k.name + "_" + r.suffix + "_Genset";
        if (names.size() >= 2) {
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "genset que agrupe as especializacoes (" + join(names, ", ") + ") de '" + k.name + "'",
                 gensetSnippet(gname, r.defMods, k.name, names)});
        } else if (names.size() == 1) {
            if (!r.flagSingleSpecific) return;
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "apenas '" + names[0] + "' especializa '" + k.name +
                     "'; o padrao requer ao menos duas especializacoes e um genset",
                 kw + " <Outro_" + kw + "> specializes " + k.name + "\n" +
                     gensetSnippet(gname, r.defMods, k.name, {names[0], "<Outro_" + kw + ">"})});
        } else {
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "'" + k.name + "' nao possui especializacoes nem genset",
                 kw + " <" + kw + "_1> specializes " + k.name + "\n" +
                     kw + " <" + kw + "_2> specializes " + k.name + "\n" +
                     gensetSnippet(gname, r.defMods, k.name, {"<" + kw + "_1>", "<" + kw + "_2>"})});
        }
        return;
    }

    for (const GensetNode* g : gs) {
        vector<string> missing;
        for (const string& n : names)
            if (!contains(g->specifics, n)) missing.push_back(n);
        if (missing.empty()) continue;
        vector<string> all = g->specifics;
        all.insert(all.end(), missing.begin(), missing.end());
        ctx.report.incomplete.push_back(
            {r.pattern, g->lineStart, reason,
             "'" + join(missing, ", ") + "' especializa(m) '" + k.name +
                 "' mas nao consta(m) em 'specifics' do genset '" + g->name + "'",
             gensetSnippet(g->name, g->modifiers, g->general, all)});
    }
}

// ============================================================================
//  Padrao RELATOR
//    relator R { @mediation -- Role1 ; @mediation -- Role2 }
//    @material relation Role1 -- nome -- Role2
// ============================================================================
inline void analyzeRelator(const PackageNode& pkg, Context& ctx) {
    const string MED = at(RS::MEDIATION);
    const string MAT = at(RS::MATERIAL);

    for (ClassNode* c : pkg.classes) {
        if (!c || c->stereotype != CS::RELATOR) continue;

        vector<string> roles;
        auto addRole = [&roles](const string& n) { if (!contains(roles, n)) roles.push_back(n); };

        for (RelationNode* m : relationsOf(*c, RS::MEDIATION)) {
            const ClassNode* t = ctx.find(m->targetClass);
            if (!t) continue;  // ja reportado em checkReferences
            Resolution res = resolve(*c, *m, ctx);

            if (res.matched && !res.coerced) {
                addRole(t->name);
            } else if (res.matched && res.coerced) {
                // COERCAO: o operando de tipo kind/subkind e convertido em role
                string parentName = t->name, newName = t->name + "_Role";
                addRole(newName);
                PackageNode* pk = ctx.pkg;
                int ls = m->lineStart, le = m->lineEnd;
                string fixText = stereo(res.to) + " " + newName + " specializes " + parentName +
                                 "\n(em " + c->name + ") " + MED + " [1..*] -- [1..*] " + newName;
                ctx.error(m->lineStart,
                          "mediacao de '" + c->name + "' aponta para '" + parentName + "' (" +
                              stereo(res.from) + "); " + MED + " exige operando do tipo " + stereo(res.to),
                          fixText,
                          stereo(res.from) + " '" + parentName + "' -> " + stereo(res.to) + " '" + newName + "'",
                          [pk, m, newName, parentName, ls, le] {
                              bool exists = false;
                              for (const ClassNode* x : pk->classes)
                                  if (x && x->name == newName) exists = true;
                              if (!exists) {
                                  ClassNode* nr = new ClassNode();
                                  nr->name = newName;
                                  nr->stereotype = CS::ROLE;
                                  nr->superclasses.push_back(parentName);
                                  nr->lineStart = ls;
                                  nr->lineEnd = le;
                                  pk->classes.push_back(nr);
                              }
                              m->targetClass = newName;
                          });
            } else {
                ctx.error(m->lineStart,
                          "mediacao de '" + c->name + "' aponta para '" + t->name + "' (" +
                              stereo(t->stereotype) + "), que nao pode ser coagido a role",
                          "Aponte a mediacao para um role.");
            }
        }

        // roles que nao especializam nenhum kind
        for (const string& rn : roles) {
            const ClassNode* rc = ctx.find(rn);
            if (rc && rc->superclasses.empty() && !isSpecificOfAnyGenset(pkg, rn))
                ctx.report.incomplete.push_back(
                    {"Relator", rc->lineStart,
                     "'" + rn + "' e role usado como operando de " + MED,
                     "role '" + rn + "' nao especializa nenhum kind",
                     "role " + rn + " specializes <Kind>"});
        }

        if (roles.size() < 2) {
            string r1 = roles.empty() ? "<Role_1>" : roles[0];
            ctx.report.incomplete.push_back(
                {"Relator", c->lineStart,
                 "'" + c->name + "' e relator: " + MED + " resolve para o padrao Relator",
                 "relator '" + c->name + "' precisa de mediacoes para ao menos dois roles (ha " +
                     std::to_string(roles.size()) + ")",
                 stereo(c->stereotype) + " " + c->name + " {\n    " + MED + " [1..*] -- [1..*] " + r1 +
                     "\n    " + MED + " [1..*] -- [1..*] <Role_2>\n}"});
            continue;
        }

        bool anyMaterial = false;
        for (size_t i = 0; i < roles.size(); ++i) {
            for (size_t j = i + 1; j < roles.size(); ++j) {
                if (hasMaterial(ctx, roles[i], roles[j])) { anyMaterial = true; continue; }
                ctx.report.incomplete.push_back(
                    {"Relator", c->lineStart,
                     "'" + c->name + "' media (" + roles[i] + ", " + roles[j] + "): operandos (role, role) pedem " + MAT,
                     "falta relacao " + MAT + " entre '" + roles[i] + "' e '" + roles[j] + "'",
                     MAT + " relation " + roles[i] + " [1..*] -- " + lowerFirst(c->name) +
                         " -- [1..*] " + roles[j]});
            }
        }
        if (anyMaterial)
            ctx.report.found.push_back({"Relator", c->lineStart, c->lineEnd,
                                        "relator '" + c->name + "' media {" + join(roles, ", ") +
                                            "} com relacao material correspondente"});
    }

    // @material entre roles sem relator que as medie -> deduz o relator
    for (const RelationNode* r : ctx.externalRels) {
        Resolution res = resolve(*r, ctx);
        if (!res.matched) continue;
        if (relatorMediates(ctx, r->sourceClass, r->targetClass)) continue;
        string rname = r->sourceClass + "_" + r->targetClass + "_Relator";
        ctx.report.incomplete.push_back(
            {"Relator", r->lineStart,
             MAT + " com operandos (role, role) resolve para o padrao Relator",
             "nenhum relator media '" + r->sourceClass + "' e '" + r->targetClass + "'",
             stereo(CS::RELATOR) + " " + rname + " {\n    " + MED + " [1..*] -- [1..*] " + r->sourceClass +
                 "\n    " + MED + " [1..*] -- [1..*] " + r->targetClass + "\n}"});
    }
}

// ============================================================================
//  Padrao MODE
//    mode M { @characterization [1..*] -- [1] Kind1
//             @externalDependence [1..*] -- [1] Kind2 }
// ============================================================================
inline void analyzeMode(const PackageNode& pkg, Context& ctx) {
    const string CHAR = at(RS::CHARACTERIZATION);
    const string DEP = at(RS::EXTERNAL_DEPENDENCE);

    for (const ClassNode* c : pkg.classes) {
        if (!c || c->stereotype != CS::MODE) continue;

        vector<RelationNode*> chars, deps;
        for (RelationNode* r : relationsOf(*c, RS::CHARACTERIZATION))
            if (resolve(*c, *r, ctx).matched) chars.push_back(r);
        for (RelationNode* r : relationsOf(*c, RS::EXTERNAL_DEPENDENCE))
            if (resolve(*c, *r, ctx).matched) deps.push_back(r);

        // coercao da cardinalidade do destino para [1]
        auto checkCard = [&](RelationNode* r) {
            if (!r->targetCardinality || normCard(r->targetCardinality) == "1") return;
            bool br = !r->targetCardinality->empty() && (*r->targetCardinality)[0] == '[';
            string novo = br ? "[1]" : "1";
            string kw = at(r->stereotype);
            ctx.warning(r->lineStart,
                        kw + " de '" + c->name + "': cardinalidade do destino difere de [1]",
                        kw + " " + bracket(r->sourceCardinality, "[1..*]") + " -- [1] " + r->targetClass,
                        "cardinalidade " + *r->targetCardinality + " -> " + novo,
                        [r, novo] { r->targetCardinality = novo; });
        };
        for (RelationNode* r : chars) checkCard(r);
        for (RelationNode* r : deps) checkCard(r);

        if (!chars.empty() && !deps.empty()) {
            for (const RelationNode* ch : chars)
                for (const RelationNode* d : deps)
                    if (ch->targetClass == d->targetClass)
                        ctx.error(d->lineStart,
                                  "mode '" + c->name + "': " + CHAR + " e " + DEP + " apontam para a mesma classe '" +
                                      ch->targetClass + "'",
                                  DEP + " [1..*] -- [1] <Outra_Classe>");
            ctx.report.found.push_back({"Mode", c->lineStart, c->lineEnd,
                                        "mode '" + c->name + "': characterization -> " + chars[0]->targetClass +
                                            ", externalDependence -> " + deps[0]->targetClass});
            continue;
        }

        string missing, code;
        if (chars.empty() && deps.empty()) {
            missing = CHAR + " e " + DEP;
            code = stereo(c->stereotype) + " " + c->name + " {\n    " + CHAR + " [1..*] -- [1] <Kind_1>\n"
                   "    " + DEP + " [1..*] -- [1] <Kind_2>\n}";
        } else if (deps.empty()) {
            missing = DEP + " (mode so possui characterization)";
            code = DEP + " [1..*] -- [1] <Kind_2>   // dentro de '" + c->name + "'";
        } else {
            missing = CHAR + " (mode so possui externalDependence)";
            code = CHAR + " [1..*] -- [1] <Kind_1>   // dentro de '" + c->name + "'";
        }
        ctx.report.incomplete.push_back(
            {"Mode", c->lineStart,
             "'" + c->name + "' e mode: relacoes com dono mode resolvem para o padrao Mode",
             "mode '" + c->name + "' sem " + missing, code});
    }
}

// ============================================================================
//  Ponto de entrada
//    applyCoercions = true  -> alem de reportar, aplica as coercoes na AST
//                              (roles criados via 'new ClassNode' pertencem a
//                              AST; libere-os junto com o restante da arvore).
// ============================================================================
inline Report analyzeProgram(ProgramNode& program, bool applyCoercions = false) {
    Context ctx(program);
    if (!ctx.pkg) {
        ctx.error(program.lineStart, "programa sem pacote principal", "Declare 'package Nome'.");
        return ctx.report;
    }
    const PackageNode& pkg = *ctx.pkg;

    checkReferences(ctx);

    // Resolucao por sobrecarga dos gensets
    for (GensetNode* g : pkg.gensets)
        if (g)
            if (const PatternRule* r = resolve(*g, ctx)) checkGenset(*r, *g, ctx);

    // Resolucao por sobrecarga de 'specializes' -> deducao de gensets que faltam
    for (const ClassNode* k : pkg.classes)
        if (k)
            for (const PatternRule& r : genRules()) deduceMissing(r, *k, pkg, ctx);

    analyzeRelator(pkg, ctx);
    analyzeMode(pkg, ctx);

    ctx.report.sortByLine();

    if (applyCoercions) {
        for (Issue& i : ctx.report.issues)
            if (i.apply) { i.apply(); i.applied = true; }
    }
    for (Issue& i : ctx.report.issues) i.apply = nullptr;  // evita ponteiros soltos no relatorio

    return ctx.report;
}

}  // namespace tonto

#endif  // TONTO_SEMANTIC_ANALYZER_HPP