// ============================================================================
//  TontoSemanticAnalyzer.hpp
//  Analisador semantico de padrões de projeto de ontologias (ODPs) para Tonto.
//
//  Padrões verificados:
//    1. Subkind   2. Role   3. Phase   4. Relator   5. Mode   6. RoleMixin
//
//  COERCÃO (conversão de um operando exigida pela operacão):
//    Quando um operando não tem o tipo (estereotipo/modificador) que o
//    "operador" do padrão exige, o analisador o converte, como 2 * 3.14
//    converte 2 para float. Exemplos:
//      - @mediation de um relator apontando para um KIND   => kind  -> role
//      - genset de subkinds/phases sem 'disjoint'          => {}    -> {disjoint}
//      - genset de roles com 'disjoint'                    => {disjoint} -> {}
//      - specific do genset sem 'specializes general'      => adiciona o 'specializes'
//    Cada coercão e reportada e, com applyCoercions = true, aplicada na AST.
//
//  SOBRECARGA (significado do operador determinado pelo tipo dos operandos):
//    Os operadores da linguagem são sobrecarregados pelos estereotipos dos
//    operandos. As funcões `resolve(...)` são as sobrecargas em C++ que
//    resolvem o significado:
//      genset (general, specifics)   ->  (kind, subkinds) = Subkind
//                                        (kind, roles)    = Role
//                                        (kind, phases)   = Phase
//                                        (roleMixin, roles) = RoleMixin
//      specializes (sub, parent)     ->  mesma tabela de assinaturas
//      @mediation / @characterization / @externalDependence (dono, destino)
//      @material (origem, destino)
//    Com isso, mesmo um padrão incompleto (ex.: kind com dois subkinds e sem
//    genset) e identificado pelos tipos dos operandos, e o trecho que falta e
//    deduzido.
//
//  USO:
//      #include "TontoSemanticAnalyzer.hpp"
//      tonto::Report rep = tonto::analyzeProgram(*root);        // so relata
//      tonto::Report rep = tonto::analyzeProgram(*root, true);  // relata e coage a AST
//      rep.print(std::cout);
//
//  REQUISITO: C++17.
// ============================================================================
#ifndef TONTO_SEMANTIC_ANALYZER_HPP
#define TONTO_SEMANTIC_ANALYZER_HPP

#include <algorithm>
#include <cctype>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../analisador_sintatico/ast.h" 

namespace tonto {

using std::string;
using std::vector;

// ============================================================================
//  ADAPTADOR (enums da AST -> categorias usadas pelos padrões)
// ============================================================================
enum class Cls { Kind, Subkind, Role, Phase, Relator, Mode, RoleMixin, Other };
enum class Rel { Mediation, Characterization, ExternalDependence, Material, Other };

inline Cls clsOf(ClassStereotype s) {
    switch (s) {
        case ClassStereotype::KIND:       return Cls::Kind;
        case ClassStereotype::SUBKIND:    return Cls::Subkind;
        case ClassStereotype::ROLE:       return Cls::Role;
        case ClassStereotype::PHASE:      return Cls::Phase;
        case ClassStereotype::RELATOR:    return Cls::Relator;
        case ClassStereotype::MODE:       return Cls::Mode;
        case ClassStereotype::ROLE_MIXIN: return Cls::RoleMixin;
        default:                          return Cls::Other;
    }
}

inline Rel relOf(RelationStereotype s) {
    switch (s) {
        case RelationStereotype::MEDIATION:           return Rel::Mediation;
        case RelationStereotype::CHARACTERIZATION:    return Rel::Characterization;
        case RelationStereotype::EXTERNAL_DEPENDENCE: return Rel::ExternalDependence;
        case RelationStereotype::MATERIAL:            return Rel::Material;
        default:                                      return Rel::Other;
    }
}

inline bool hasMod(const GensetNode& g, GensetModifier m) {
    return std::find(g.modifiers.begin(), g.modifiers.end(), m) != g.modifiers.end();
}
inline bool isDisjoint(const GensetNode& g) { return hasMod(g, GensetModifier::DISJOINT); }
inline bool isComplete(const GensetNode& g) { return hasMod(g, GensetModifier::COMPLETE); }

// ============================================================================
//  Utilitarios de texto
// ============================================================================
inline const char* clsKeyword(Cls c) {
    switch (c) {
        case Cls::Kind:      return "kind";
        case Cls::Subkind:   return "subkind";
        case Cls::Role:      return "role";
        case Cls::Phase:     return "phase";
        case Cls::Relator:   return "relator";
        case Cls::Mode:      return "mode";
        case Cls::RoleMixin: return "roleMixin";
        default:             return "class";
    }
}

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

inline string modsText(bool d, bool c) {
    string r = "{";
    if (d) r += "disjoint";
    if (d && c) r += ", ";
    if (c) r += "complete";
    return r + "}";
}

inline string gensetSnippet(const string& name, bool disjoint, bool complete,
                            const string& general, const vector<string>& specifics) {
    std::ostringstream o;
    if (disjoint) o << "disjoint ";
    if (complete) o << "complete ";
    o << "genset " << name << " {\n"
      << "    general " << general << "\n"
      << "    specifics " << join(specifics, ", ") << "\n}";
    return o.str();
}

// ============================================================================
//  Relatorio unificado
// ============================================================================
enum class Level { Error, Warning };

struct Found {             // (1) padrão encontrado
    string pattern;
    int lineStart, lineEnd;
    string detail;
};

struct Issue {             // (2) erro corrigivel por coercão
    Level level;
    int line;
    string message;
    string coercion;                 // ex.: "kind -> role" (vazio se não ha coercão)
    string fix;                      // codigo resultante da coercão
    std::function<void()> apply;     // aplica a coercão na AST (pode ser vazio)
    bool applied = false;
};

struct Incomplete {        // (3) padrão incompleto deduzido por sobrecarga
    string pattern;
    int line;
    string reason;                   // como a resolucão por operandos chegou ão padrão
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
        os << bar << "\n\n ANÁLISE SEMÂNTICA - PADRÕES DE PROJETO DE ONTOLOGIAS (TONTO)\n" << bar << "\n\n";

        os << "[1] PADRÕES ENCONTRADOS (" << found.size() << ")\n";
        if (found.empty()) os << "    (nenhum)\n";
        for (const auto& f : found) {
            os << "  - " << f.pattern << " pattern | linhas " << f.lineStart;
            if (f.lineEnd != f.lineStart) os << "-" << f.lineEnd;
            os << "\n      " << f.detail << "\n";
        }

        os << "\n[2] ERROS / AVISOS - CORRECÃO POR COERCÃO (" << issues.size() << ")\n";
        if (issues.empty()) os << "    (nenhum)\n";
        for (const auto& i : issues) {
            os << "  - " << (i.level == Level::Error ? "ERRO  " : "AVISO ") << "| linha " << i.line
               << ": " << i.message << "\n";
            if (!i.coercion.empty())
                os << "      Coercão: " << i.coercion << (i.applied ? "  [aplicada na AST]" : "") << "\n";
            if (!i.fix.empty()) os << "      Resultado esperado:\n" << indent(i.fix, "        ") << "\n";
        }

        os << "\n[3] PADROES INCOMPLETOS - DEDUCÃO POR SOBRECARGA (" << incomplete.size() << ")\n";
        if (incomplete.empty()) os << "    (nenhum)\n";
        for (const auto& p : incomplete) {
            os << "  - " << p.pattern << " pattern incompleto | linha " << p.line << "\n"
               << "      Resolucão: " << p.reason << "\n"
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
    bool homogeneous(const GensetNode& g, Cls& out) const {
        if (g.specifics.empty()) return false;
        bool first = true;
        for (const string& s : g.specifics) {
            const ClassNode* c = find(s);
            if (!c) return false;
            Cls k = clsOf(c->stereotype);
            if (first) { out = k; first = false; }
            else if (k != out) return false;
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

inline bool specializes(const ClassNode& c, const string& parent) {
    return contains(c.superclasses, parent);
}

inline vector<const ClassNode*> subclassesOf(const PackageNode& pkg, const string& parent, Cls kind) {
    vector<const ClassNode*> r;
    for (const ClassNode* c : pkg.classes)
        if (c && clsOf(c->stereotype) == kind && specializes(*c, parent)) r.push_back(c);
    return r;
}

inline vector<RelationNode*> relationsOf(const ClassNode& c, Rel kind) {
    vector<RelationNode*> r;
    for (RelationNode* rel : c.internalRelations)
        if (rel && relOf(rel->stereotype) == kind) r.push_back(rel);
    return r;
}

inline bool isSpecificOfAnyGenset(const PackageNode& pkg, const string& name) {
    for (const GensetNode* g : pkg.gensets)
        if (g && contains(g->specifics, name)) return true;
    return false;
}

inline bool inList(const vector<Cls>& v, Cls c) { return std::find(v.begin(), v.end(), c) != v.end(); }

inline bool hasMaterial(const Context& ctx, const string& a, const string& b) {
    for (const RelationNode* r : ctx.externalRels) {
        if (relOf(r->stereotype) != Rel::Material) continue;
        if ((r->sourceClass == a && r->targetClass == b) || (r->sourceClass == b && r->targetClass == a))
            return true;
    }
    return false;
}

inline bool relatorMediates(const Context& ctx, const string& a, const string& b) {
    for (const auto& kv : ctx.symbols) {
        const ClassNode* c = kv.second;
        if (clsOf(c->stereotype) != Cls::Relator) continue;
        bool ha = false, hb = false;
        for (const RelationNode* m : relationsOf(*c, Rel::Mediation)) {
            if (m->targetClass == a) ha = true;
            if (m->targetClass == b) hb = true;
        }
        if (ha && hb) return true;
    }
    return false;
}

// ============================================================================
//  TABELA DE ASSINATURAS (padrões baseados em genset)
//  Cada regra e uma assinatura de operandos: (parents, specific).
// ============================================================================
enum class PatternId { Subkind, Role, Phase, Relator, Mode, RoleMixin };
enum class Req { Required, Forbidden, Optional };

struct PatternRule {
    PatternId id;
    string pattern;            // nome exibido
    vector<Cls> parents;       // estereotipos aceitos para o operando 'general'
    Cls specific;              // estereotipo do operando 'specifics'
    Req disjoint;              // regra para 'disjoint'
    Req complete;              // regra para 'complete'
    bool requireSpecializes;   // specifics devem declarar 'specializes general'
    bool reportEmptyParent;    // reportar 'general' sem especializacões nem genset
    bool flagSingleSpecific;   // reportar quando ha so 1 especializacão sem genset
    string suffix;             // nome do genset deduzido
    bool defDisjoint;          // modificadores do genset deduzido
    bool defComplete;
};

inline const vector<PatternRule>& genRules() {
    static const vector<PatternRule> rules = {
        {PatternId::Subkind, "Subkind", {Cls::Kind, Cls::Subkind}, Cls::Subkind,
         Req::Required, Req::Optional, true, false, true, "Subkind", true, true},
        {PatternId::Role, "Role", {Cls::Kind, Cls::Subkind}, Cls::Role,
         Req::Forbidden, Req::Optional, true, false, false, "Role", false, true},
        {PatternId::Phase, "Phase", {Cls::Kind, Cls::Subkind}, Cls::Phase,
         Req::Required, Req::Optional, true, false, true, "Phase", true, true},
        // RoleMixin: exemplo do enunciado traz 'disjoint complete'. Os roles NÃO
        // precisam declarar 'specializes' o mixin (o genset ja faz isso).
        {PatternId::RoleMixin, "RoleMixin", {Cls::RoleMixin}, Cls::Role,
         Req::Required, Req::Required, false, true, true, "RoleMixin", true, true},
    };
    return rules;
}

// ============================================================================
//  SOBRECARGA: resolve(...) determina o significado do operador pelos tipos
//  (estereotipos) dos operandos.
// ============================================================================
struct Resolution {
    bool matched = false;     // algum padrão foi resolvido
    bool coerced = false;     // so casou apos coagir um operando
    PatternId pattern = PatternId::Relator;
    Cls from = Cls::Other;    // tipo original do operando coagido
    Cls to = Cls::Other;      // tipo para o qual foi coagido
};

// (1) operador 'genset': operandos = (general, specifics)
inline const PatternRule* resolve(const GensetNode& g, const Context& ctx) {
    const ClassNode* gen = ctx.find(g.general);
    Cls hc = Cls::Other;
    if (!gen || !ctx.homogeneous(g, hc)) return nullptr;
    Cls gc = clsOf(gen->stereotype);
    for (const PatternRule& r : genRules())
        if (inList(r.parents, gc) && r.specific == hc) return &r;
    return nullptr;
}

// (2) operador 'specializes': operandos = (sub, parent)
inline const PatternRule* resolve(const ClassNode& sub, const ClassNode& parent) {
    Cls sc = clsOf(sub.stereotype), pc = clsOf(parent.stereotype);
    for (const PatternRule& r : genRules())
        if (r.specific == sc && inList(r.parents, pc)) return &r;
    return nullptr;
}

// (3) relacão interna: operandos = (classe dona, classe alvo)
inline Resolution resolve(const ClassNode& owner, const RelationNode& rel, const Context& ctx) {
    Resolution res;
    const ClassNode* t = ctx.find(rel.targetClass);
    if (!t) return res;
    Cls oc = clsOf(owner.stereotype), tc = clsOf(t->stereotype);
    switch (relOf(rel.stereotype)) {
        case Rel::Mediation:
            if (oc == Cls::Relator) {
                res.pattern = PatternId::Relator;
                if (tc == Cls::Role) {
                    res.matched = true;
                } else if (tc == Cls::Kind || tc == Cls::Subkind) {
                    res.matched = res.coerced = true;   // coercão kind -> role
                    res.from = tc;
                    res.to = Cls::Role;
                }
            }
            break;
        case Rel::Characterization:
        case Rel::ExternalDependence:
            if (oc == Cls::Mode && tc != Cls::Mode) {
                res.pattern = PatternId::Mode;
                res.matched = true;
            }
            break;
        default: break;
    }
    return res;
}

// (4) relacão externa: operandos = (origem, destino)
inline Resolution resolve(const RelationNode& ext, const Context& ctx) {
    Resolution res;
    const ClassNode* a = ctx.find(ext.sourceClass);
    const ClassNode* b = ctx.find(ext.targetClass);
    if (!a || !b) return res;
    if (relOf(ext.stereotype) == Rel::Material && clsOf(a->stereotype) == Cls::Role &&
        clsOf(b->stereotype) == Cls::Role) {
        res.pattern = PatternId::Relator;
        res.matched = true;
    }
    return res;
}

// ============================================================================
//  Verificacões gerais (referencias indefinidas, gensets heterogeneos)
// ============================================================================
inline void checkReferences(Context& ctx) {
    if (!ctx.pkg) return;
    const PackageNode& pkg = *ctx.pkg;

    for (const GensetNode* g : pkg.gensets) {
        if (!g) continue;
        bool allDefined = true;

        if (!ctx.find(g->general))
            ctx.error(g->lineStart, "genset '" + g->name + "': classe geral '" + g->general + "' não declarada",
                      "Declare a classe '" + g->general + "' ou corrija o nome em 'general'.");
        for (const string& s : g->specifics) {
            if (!ctx.find(s)) {
                allDefined = false;
                ctx.error(g->lineStart, "genset '" + g->name + "': specific '" + s + "' não declarado",
                          "Declare a classe '" + s + "' ou remova-a de 'specifics'.");
            }
        }
        if (g->specifics.size() < 2)
            ctx.warning(g->lineStart, "genset '" + g->name + "' possui menos de 2 specifics",
                        "Um genset deve agrupar ão menos duas especializacões de '" + g->general + "'.");

        // operandos de tipos diferentes: não ha sobrecarga aplicavel
        if (allDefined && !g->specifics.empty()) {
            std::map<Cls, vector<string>> groups;
            for (const string& s : g->specifics) groups[clsOf(ctx.find(s)->stereotype)].push_back(s);
            if (groups.size() > 1) {
                std::ostringstream fix, msg;
                fix << "Divida em gensets distintos, um por estereotipo:";
                msg << "genset '" << g->name << "' mistura estereotipos nos operandos (";
                bool first = true;
                for (const auto& kv : groups) {
                    msg << (first ? "" : ", ") << clsKeyword(kv.first) << ": " << join(kv.second, "/");
                    first = false;
                    bool disj = (kv.first == Cls::Subkind || kv.first == Cls::Phase);
                    fix << "\n" << gensetSnippet(g->name + "_" + clsKeyword(kv.first), disj, false,
                                                  g->general, kv.second);
                }
                msg << "); nenhuma sobrecarga de 'genset' se aplica";
                ctx.error(g->lineStart, msg.str(), fix.str());
            }
        }
    }

    auto checkRel = [&](const RelationNode* r) {
        if (!r) return;
        if (!r->sourceClass.empty() && !ctx.find(r->sourceClass))
            ctx.error(r->lineStart, "relacão referencia classe de origem não declarada: '" + r->sourceClass + "'",
                      "Declare '" + r->sourceClass + "' ou corrija o nome.");
        if (!r->targetClass.empty() && !ctx.find(r->targetClass))
            ctx.error(r->lineStart, "relacão referencia classe de destino não declarada: '" + r->targetClass + "'",
                      "Declare '" + r->targetClass + "' ou corrija o nome.");
    };
    for (const ClassNode* c : pkg.classes) {
        if (!c) continue;
        for (const RelationNode* r : c->internalRelations) checkRel(r);
    }
    for (const RelationNode* r : pkg.externalRelations) checkRel(r);
}

// ============================================================================
//  Padrões baseados em genset: Subkind, Role, Phase, RoleMixin
// ============================================================================

// Coercão de um modificador do genset: {mods} -> {mods'}
inline void checkModifier(Context& ctx, GensetNode& g, const PatternRule& r, Req req,
                          GensetModifier mod, const char* name) {
    bool has = hasMod(g, mod);
    bool dj = isDisjoint(g), cp = isComplete(g);
    GensetNode* gp = &g;
    bool isDj = (mod == GensetModifier::DISJOINT);

    if (req == Req::Required && !has) {
        bool nd = dj || isDj, nc = cp || !isDj;
        ctx.error(g.lineStart,
                  "genset '" + g.name + "' no padrão " + r.pattern + " deve ser '" + name + "'",
                  gensetSnippet(g.name, nd, nc, g.general, g.specifics),
                  "modificadores " + modsText(dj, cp) + " -> " + modsText(nd, nc),
                  [gp, mod] { if (!hasMod(*gp, mod)) gp->modifiers.push_back(mod); });
    } else if (req == Req::Forbidden && has) {
        bool nd = dj && !isDj, nc = cp && isDj;
        ctx.error(g.lineStart,
                  "genset '" + g.name + "' no padrão " + r.pattern + " NÃO deve ser '" + name + "'",
                  gensetSnippet(g.name, nd, nc, g.general, g.specifics),
                  "modificadores " + modsText(dj, cp) + " -> " + modsText(nd, nc),
                  [gp, mod] {
                      gp->modifiers.erase(std::remove(gp->modifiers.begin(), gp->modifiers.end(), mod),
                                          gp->modifiers.end());
                  });
    }
}

// Genset cuja sobrecarga foi resolvida para a regra 'r'.
inline void checkGenset(const PatternRule& r, GensetNode& g, Context& ctx) {
    ctx.report.found.push_back({r.pattern, g.lineStart, g.lineEnd,
                                "genset '" + g.name + "': " + g.general + " -> {" + join(g.specifics, ", ") + "}"});

    checkModifier(ctx, g, r, r.disjoint, GensetModifier::DISJOINT, "disjoint");
    checkModifier(ctx, g, r, r.complete, GensetModifier::COMPLETE, "complete");

    if (!r.requireSpecializes) return;
    for (const string& s : g.specifics) {
        ClassNode* c = ctx.find(s);
        if (!c || specializes(*c, g.general)) continue;
        string parent = g.general;
        vector<string> after = c->superclasses;
        after.push_back(parent);
        ctx.error(c->lineStart,
                  "'" + s + "' esta no genset '" + g.name + "' mas não declara 'specializes " + parent + "'",
                  string(clsKeyword(r.specific)) + " " + s + " specializes " + join(after, ", "),
                  "superclasses {" + join(c->superclasses, ", ") + "} -> {" + join(after, ", ") + "}",
                  [c, parent] { if (!contains(c->superclasses, parent)) c->superclasses.push_back(parent); });
    }
}

// Deducão: classe 'k' usada como operando 'general' em 'specializes' sem o genset completo.
inline void deduceMissing(const PatternRule& r, const ClassNode& k, const PackageNode& pkg, Context& ctx) {
    if (!inList(r.parents, clsOf(k.stereotype))) return;

    vector<const ClassNode*> subs;
    for (const ClassNode* s : subclassesOf(pkg, k.name, r.specific))
        if (resolve(*s, k) == &r) subs.push_back(s);

    vector<const GensetNode*> gs;
    for (const GensetNode* g : pkg.gensets)
        if (g && g->general == k.name && resolve(*g, ctx) == &r) gs.push_back(g);

    if (subs.empty() && (!gs.empty() || !r.reportEmptyParent)) return;

    vector<string> names;
    for (const ClassNode* s : subs) names.push_back(s->name);
    const string kw = clsKeyword(r.specific);
    const string pkw = clsKeyword(clsOf(k.stereotype));
    string reason = names.empty()
        ? "'" + k.name + "' e " + pkw + ": como operando 'general' resolve para o padrão " + r.pattern
        : "'specializes' com operandos (" + kw + ", " + pkw + ") resolve para o padrão " + r.pattern;

    if (gs.empty()) {
        string gname = k.name + "_" + r.suffix + "_Genset";
        if (names.size() >= 2) {
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "genset que agrupe as especializacões (" + join(names, ", ") + ") de '" + k.name + "'",
                 gensetSnippet(gname, r.defDisjoint, r.defComplete, k.name, names)});
        } else if (names.size() == 1) {
            if (!r.flagSingleSpecific) return;
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "apenas '" + names[0] + "' especializa '" + k.name +
                     "'; o padrão requer ão menos duas especializacões e um genset",
                 kw + " <Outro_" + kw + "> specializes " + k.name + "\n" +
                     gensetSnippet(gname, r.defDisjoint, r.defComplete, k.name,
                                   {names[0], "<Outro_" + kw + ">"})});
        } else {
            ctx.report.incomplete.push_back(
                {r.pattern, k.lineStart, reason,
                 "'" + k.name + "' não possui especializacões nem genset",
                 kw + " <" + kw + "_1> specializes " + k.name + "\n" +
                     kw + " <" + kw + "_2> specializes " + k.name + "\n" +
                     gensetSnippet(gname, r.defDisjoint, r.defComplete, k.name,
                                   {"<" + kw + "_1>", "<" + kw + "_2>"})});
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
                 "' mas não consta(m) em 'specifics' do genset '" + g->name + "'",
             gensetSnippet(g->name, isDisjoint(*g), isComplete(*g), g->general, all)});
    }
}

// ============================================================================
//  Padrão RELATOR
//    relator R { @mediation -- Role1 ; @mediation -- Role2 }
//    @material relation Role1 -- nome -- Role2
// ============================================================================
inline void analyzeRelator(const PackageNode& pkg, Context& ctx) {
    for (ClassNode* c : pkg.classes) {
        if (!c || clsOf(c->stereotype) != Cls::Relator) continue;

        vector<string> roles;
        auto addRole = [&roles](const string& n) { if (!contains(roles, n)) roles.push_back(n); };

        for (RelationNode* m : relationsOf(*c, Rel::Mediation)) {
            const ClassNode* t = ctx.find(m->targetClass);
            if (!t) continue;  // ja reportado em checkReferences
            Resolution res = resolve(*c, *m, ctx);

            if (res.matched && !res.coerced) {
                addRole(t->name);
            } else if (res.matched && res.coerced) {
                // COERCÃO: o operando de tipo kind/subkind e convertido em role
                string parentName = t->name, newName = t->name + "_Role";
                addRole(newName);
                PackageNode* pk = ctx.pkg;
                int ls = m->lineStart, le = m->lineEnd;
                string fixText = "role " + newName + " specializes " + parentName +
                                 "\n(em " + c->name + ") @mediation [1..*] -- [1..*] " + newName;
                ctx.error(m->lineStart,
                          "mediacão de '" + c->name + "' aponta para '" + parentName + "' (" +
                              clsKeyword(res.from) + "); @mediation exige operando do tipo role",
                          fixText,
                          string(clsKeyword(res.from)) + " '" + parentName + "' -> role '" + newName + "'",
                          [pk, m, newName, parentName, ls, le] {
                              bool exists = false;
                              for (const ClassNode* x : pk->classes)
                                  if (x && x->name == newName) exists = true;
                              if (!exists) {
                                  ClassNode* nr = new ClassNode();
                                  nr->name = newName;
                                  nr->stereotype = ClassStereotype::ROLE;
                                  nr->superclasses.push_back(parentName);
                                  nr->lineStart = ls;
                                  nr->lineEnd = le;
                                  pk->classes.push_back(nr);
                              }
                              m->targetClass = newName;
                          });
            } else {
                ctx.error(m->lineStart,
                          "mediacão de '" + c->name + "' aponta para '" + t->name + "', que não pode ser coagido a role",
                          "Aponte a mediacão para um role.");
            }
        }

        // roles que não especializam nenhum kind
        for (const string& rn : roles) {
            const ClassNode* rc = ctx.find(rn);
            if (rc && rc->superclasses.empty() && !isSpecificOfAnyGenset(pkg, rn))
                ctx.report.incomplete.push_back(
                    {"Relator", rc->lineStart,
                     "'" + rn + "' e role usado como operando de @mediation",
                     "role '" + rn + "' não especializa nenhum kind",
                     "role " + rn + " specializes <Kind>"});
        }

        if (roles.size() < 2) {
            string r1 = roles.empty() ? "<Role_1>" : roles[0];
            ctx.report.incomplete.push_back(
                {"Relator", c->lineStart,
                 "'" + c->name + "' e relator: @mediation resolve para o padrão Relator",
                 "relator '" + c->name + "' precisa de mediacões para ão menos dois roles (ha " +
                     std::to_string(roles.size()) + ")",
                 "relator " + c->name + " {\n    @mediation [1..*] -- [1..*] " + r1 +
                     "\n    @mediation [1..*] -- [1..*] <Role_2>\n}"});
            continue;
        }

        bool anyMaterial = false;
        for (size_t i = 0; i < roles.size(); ++i) {
            for (size_t j = i + 1; j < roles.size(); ++j) {
                if (hasMaterial(ctx, roles[i], roles[j])) { anyMaterial = true; continue; }
                ctx.report.incomplete.push_back(
                    {"Relator", c->lineStart,
                     "'" + c->name + "' media (" + roles[i] + ", " + roles[j] + "): operandos (role, role) pedem @material",
                     "falta relacão @material entre '" + roles[i] + "' e '" + roles[j] + "'",
                     "@material relation " + roles[i] + " [1..*] -- " + lowerFirst(c->name) +
                         " -- [1..*] " + roles[j]});
            }
        }
        if (anyMaterial)
            ctx.report.found.push_back({"Relator", c->lineStart, c->lineEnd,
                                        "relator '" + c->name + "' media {" + join(roles, ", ") +
                                            "} com relacão material correspondente"});
    }

    // @material entre roles sem relator que as medie -> deduz o relator
    for (const RelationNode* r : ctx.externalRels) {
        Resolution res = resolve(*r, ctx);
        if (!res.matched) continue;
        if (relatorMediates(ctx, r->sourceClass, r->targetClass)) continue;
        string rname = r->sourceClass + "_" + r->targetClass + "_Relator";
        ctx.report.incomplete.push_back(
            {"Relator", r->lineStart,
             "@material com operandos (role, role) resolve para o padrão Relator",
             "nenhum relator media '" + r->sourceClass + "' e '" + r->targetClass + "'",
             "relator " + rname + " {\n    @mediation [1..*] -- [1..*] " + r->sourceClass +
                 "\n    @mediation [1..*] -- [1..*] " + r->targetClass + "\n}"});
    }
}

// ============================================================================
//  Padrão MODE
//    mode M { @characterization [1..*] -- [1] Kind1
//             @externalDependence [1..*] -- [1] Kind2 }
// ============================================================================
inline void analyzeMode(const PackageNode& pkg, Context& ctx) {
    for (const ClassNode* c : pkg.classes) {
        if (!c || clsOf(c->stereotype) != Cls::Mode) continue;

        vector<RelationNode*> chars, deps;
        for (RelationNode* r : relationsOf(*c, Rel::Characterization))
            if (resolve(*c, *r, ctx).matched) chars.push_back(r);
        for (RelationNode* r : relationsOf(*c, Rel::ExternalDependence))
            if (resolve(*c, *r, ctx).matched) deps.push_back(r);

        // coercão da cardinalidade do destino para [1]
        auto checkCard = [&](RelationNode* r, const char* kw) {
            if (!r->targetCardinality || normCard(r->targetCardinality) == "1") return;
            bool br = !r->targetCardinality->empty() && (*r->targetCardinality)[0] == '[';
            string novo = br ? "[1]" : "1";
            ctx.warning(r->lineStart,
                        string("@") + kw + " de '" + c->name + "': cardinalidade do destino difere de [1]",
                        string("@") + kw + " " + bracket(r->sourceCardinality, "[1..*]") + " -- [1] " + r->targetClass,
                        "cardinalidade " + *r->targetCardinality + " -> " + novo,
                        [r, novo] { r->targetCardinality = novo; });
        };
        for (RelationNode* r : chars) checkCard(r, "characterization");
        for (RelationNode* r : deps) checkCard(r, "externalDependence");

        if (!chars.empty() && !deps.empty()) {
            for (const RelationNode* ch : chars)
                for (const RelationNode* d : deps)
                    if (ch->targetClass == d->targetClass)
                        ctx.error(d->lineStart,
                                  "mode '" + c->name + "': @characterization e @externalDependence apontam para a mesma classe '" +
                                      ch->targetClass + "'",
                                  "@externalDependence [1..*] -- [1] <Outra_Classe>");
            ctx.report.found.push_back({"Mode", c->lineStart, c->lineEnd,
                                        "mode '" + c->name + "': characterization -> " + chars[0]->targetClass +
                                            ", externalDependence -> " + deps[0]->targetClass});
            continue;
        }

        string missing, code;
        if (chars.empty() && deps.empty()) {
            missing = "@characterization e @externalDependence";
            code = "mode " + c->name + " {\n    @characterization [1..*] -- [1] <Kind_1>\n"
                   "    @externalDependence [1..*] -- [1] <Kind_2>\n}";
        } else if (deps.empty()) {
            missing = "@externalDependence (mode so possui characterization)";
            code = "@externalDependence [1..*] -- [1] <Kind_2>   // dentro de '" + c->name + "'";
        } else {
            missing = "@characterization (mode so possui externalDependence)";
            code = "@characterization [1..*] -- [1] <Kind_1>   // dentro de '" + c->name + "'";
        }
        ctx.report.incomplete.push_back(
            {"Mode", c->lineStart,
             "'" + c->name + "' e mode: relacões com dono mode resolvem para o padrão Mode",
             "mode '" + c->name + "' sem " + missing, code});
    }
}

// ============================================================================
//  Ponto de entrada
//    applyCoercions = true  -> alem de reportar, aplica as coercões na AST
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

    // Resolucão por sobrecarga dos gensets
    for (GensetNode* g : pkg.gensets)
        if (g)
            if (const PatternRule* r = resolve(*g, ctx)) checkGenset(*r, *g, ctx);

    // Resolucão por sobrecarga de 'specializes' -> deducão de gensets que faltam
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