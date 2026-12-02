#pragma once

#include <memory>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct Node {
    int lineStart;
    int lineEnd;

    virtual ~Node() = default;
};

enum class ClassStereotype {
    EVENT,
    SITUATION,
    PROCESS,
    CATEGORY,
    MIXIN,
    PHASE_MIXIN,
    ROLE_MIXIN,
    HISTORICAL_MIXIN,
    HISTORICAL_ROLE,
    HISTORICAL_ROLE_MIXIN,
    KIND,
    COLLECTIVE,
    QUANTITY,
    QUALITY,
    MODE,
    INTRINSIC_MODES,
    EXTRINSIC_MODES,
    SUBKIND,
    PHASE,
    ROLE,
    RELATOR,
    OTHER
};

enum class GensetModifier {
    DISJOINT,
    COMPLETE,
    OVERLAPPING,
    INCOMPLETE
};

inline string gensetModifierToString(GensetModifier modifier) {
    switch (modifier) {
        case GensetModifier::DISJOINT: return "disjoint";
        case GensetModifier::COMPLETE: return "complete";
        case GensetModifier::OVERLAPPING: return "overlapping";
        case GensetModifier::INCOMPLETE: return "incomplete";
        default: return "unknown";
    }
}

enum class RelationKind {
    INTERNAL,
    EXTERNAL
};

enum class RelationStereotype {
    COMPONENT_OF,
    MEMBER_OF,
    SUB_COLLECTION_OF,
    SUB_QUALITY_OF,
    MEDIATION,
    MATERIAL,
    DERIVATION,
    COMPARATIVE,
    CHARACTERIZATION,
    EXTERNAL_DEPENDENCE,
    INSTANTIATION,
    TERMINATION,
    PARTICIPATIONAL,
    PARTICIPATION,
    HISTORICAL_DEPENDENCE,
    CREATION,
    MANIFESTATION,
    BRINGS_ABOUT,
    TRIGGERS,
    COMPOSITION,
    AGGREGATION,
    INHERENCE,
    VALUE,
    FORMAL,
    CONSTITUTION,
    DEFAULT
};

inline string relStereotypeToString(RelationStereotype stereotype) {
    switch (stereotype) {
        case RelationStereotype::COMPONENT_OF: return "componentOf";
        case RelationStereotype::MEMBER_OF: return "memberOf";
        case RelationStereotype::SUB_COLLECTION_OF: return "subCollectionOf";
        case RelationStereotype::SUB_QUALITY_OF: return "subQualityOf";
        case RelationStereotype::MEDIATION: return "mediation";
        case RelationStereotype::MATERIAL: return "material";
        case RelationStereotype::DERIVATION: return "derivation";
        case RelationStereotype::COMPARATIVE: return "comparative";
        case RelationStereotype::CHARACTERIZATION: return "characterization";
        case RelationStereotype::EXTERNAL_DEPENDENCE: return "externalDependence";
        case RelationStereotype::INSTANTIATION: return "instantiation";
        case RelationStereotype::TERMINATION: return "termination";
        case RelationStereotype::PARTICIPATIONAL: return "participational";
        case RelationStereotype::PARTICIPATION: return "participation";
        case RelationStereotype::HISTORICAL_DEPENDENCE: return "historicalDependence";
        case RelationStereotype::CREATION: return "creation";
        case RelationStereotype::MANIFESTATION: return "manifestation";
        case RelationStereotype::BRINGS_ABOUT: return "bringsAbout";
        case RelationStereotype::TRIGGERS: return "triggers";
        case RelationStereotype::COMPOSITION: return "composition";
        case RelationStereotype::AGGREGATION: return "aggregation";
        case RelationStereotype::INHERENCE: return "inherence";
        case RelationStereotype::VALUE: return "value";
        case RelationStereotype::FORMAL: return "formal";
        case RelationStereotype::CONSTITUTION: return "constitution";
        case RelationStereotype::DEFAULT: return "default";
        default: return "unknown";
    }
}

inline string classStereotypeToString(ClassStereotype stereotype) {
    switch (stereotype) {
        case ClassStereotype::EVENT: return "event";
        case ClassStereotype::SITUATION: return "situation";
        case ClassStereotype::PROCESS: return "process";
        case ClassStereotype::CATEGORY: return "category";
        case ClassStereotype::MIXIN: return "mixin";
        case ClassStereotype::PHASE_MIXIN: return "phaseMixin";
        case ClassStereotype::ROLE_MIXIN: return "roleMixin";
        case ClassStereotype::HISTORICAL_MIXIN: return "historicalMixin";
        case ClassStereotype::HISTORICAL_ROLE: return "historicalRole";
        case ClassStereotype::HISTORICAL_ROLE_MIXIN: return "historicalRoleMixin";
        case ClassStereotype::KIND: return "kind";
        case ClassStereotype::COLLECTIVE: return "collective";
        case ClassStereotype::QUANTITY: return "quantity";
        case ClassStereotype::QUALITY: return "quality";
        case ClassStereotype::MODE: return "mode";
        case ClassStereotype::INTRINSIC_MODES: return "intrinsicModes";
        case ClassStereotype::EXTRINSIC_MODES: return "extrinsicModes";
        case ClassStereotype::SUBKIND: return "subkind";
        case ClassStereotype::PHASE: return "phase";
        case ClassStereotype::ROLE: return "role";
        case ClassStereotype::RELATOR: return "relator";
        default: return "unknown";
    }
}

struct GensetNode : public Node {
    string name;
    vector<GensetModifier> modifiers;
    string general;
    vector<string> specifics;
};

struct GensetBody {
    string general;
    vector<string> specifics;
};

struct RelationNode : public Node {
    RelationKind kind;
    RelationStereotype stereotype;

    string sourceClass;
    string targetClass;

    optional<string> relationName;

    optional<string> sourceCardinality;
    optional<string> targetCardinality;
};

struct ClassNode : public Node {
    string name;
    ClassStereotype stereotype;

    vector<string> superclasses;

    vector<string> attributes;

    vector<RelationNode*> internalRelations;

    inline ~ClassNode() {
        for (auto relation : internalRelations) {
            delete relation;
        }
    }
};

struct PackageNode : public Node {
    string name;

    vector<ClassNode*> classes;
    vector<GensetNode*> gensets;
    vector<RelationNode*> externalRelations;

    inline ~PackageNode() {
        for (auto classNode : classes) {
            delete classNode;
        }

        for (auto gensetNode : gensets) {
            delete gensetNode;
        }

        for (auto relations : externalRelations) {
            delete relations;
        }
    }
};

struct ProgramNode : public Node {
    vector<PackageNode*> imports;
    PackageNode* package = nullptr;

    inline ~ProgramNode() {
        for (auto importNode : imports) {
            delete importNode;
        }

        if (package != nullptr) {
            delete package;
        }
    }
};

inline void showTree(ProgramNode* root) {
    if (root == nullptr) {
        cout << "Não foi possível gerar a árvore sintática.\n\n";
        return;
    }

    cout << "=================================================================\n\n";
    cout << "ÁRVORE SINTÁTICA\n\n";
    cout << "=================================================================\n\n";

    // Importações
    if(!root->imports.empty()) {
        cout << "📫 IMPORTS:\n";
        for(PackageNode* p : root->imports) {
            cout << "  • " << p->name << '\n';
        }
    }

    // Pacote
    cout << "\n📦 PACOTE: " << root->package->name << '\n';


    // Gensets
    if(!root->package->gensets.empty()) {
        for(GensetNode* g : root->package->gensets) {
            cout << "  🏷️  GENSET: " << g->name
            << "\n    Modificadores: [";
            for(GensetModifier m: g->modifiers) {
                cout << gensetModifierToString(m) << ", ";
            }
            cout << "\b\b]\n";
            cout << "    Geral: " << g->general
            << "\n    Específicos: [";
            for(string s: g->specifics) {
                cout << s << ", ";
            }
            cout << "\b\b]\n";
        }
    }

    // Relações externas
    if(!root->package->externalRelations.empty()) {
        for(RelationNode* e : root->package->externalRelations) {
            cout << "  🔗 RELAÇÃO EXTERNA: " << e->relationName.value_or("[sem nome]") << '\n';
        }
    }

    // Classes
    for(ClassNode* c : root->package->classes) {
        cout << "  📄 CLASSE: " << c->name << " <<"
        << classStereotypeToString(c->stereotype) 
        << ">>";

        if(!c->superclasses.empty()) {
            cout << "\n    ➡️  SPECIALIZES: [";
            for(string s: c->superclasses) {
                cout << s << ", ";
            }
            cout << "\b\b]\n";
        }

        // Relações internas
        if(!c->internalRelations.empty()) {
            for(RelationNode* i : c->internalRelations) {
                cout << "    🧩 RELAÇÃO INTERNA: "
                << "<<" << relStereotypeToString(i->stereotype) << ">> "
                << i->relationName.value_or("") << "\n";
                cout << "      " 
                << c->name << " "
                << i->sourceCardinality.value_or("") << " "
                << i->targetCardinality.value_or("") << " "
                << i->targetClass
                << '\n';
            }
        }
    }
}