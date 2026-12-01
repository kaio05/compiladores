#pragma once

#include <string>
#include <optional>
#include <memory>
#include <iostream>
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
    RELATOR
};

enum class GensetModifier {
    DISJOINT,
    COMPLETE,
    OVERLAPPING,
    INCOMPLETE
};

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

inline string toString(RelationStereotype stereotype) {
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

// struct Cardinality {
//     int min;
//     optional<int> max; // nullopt representa *
// };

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
};

struct PackageNode : public Node {
    string name;

    vector<ClassNode*> classes;
    vector<GensetNode*> gensets;
    vector<RelationNode*> externalRelations;
};

struct ProgramNode : public Node {
    vector<PackageNode*> imports;
    PackageNode* package;
};

inline void showTree(ProgramNode* root) {
    cout << "=================================================================\n\n";
    if(!root->imports.empty()) {
        cout << "\nImports:\n";
        for(PackageNode* p : root->imports) {
            cout << '\t' << p->name << '\n';
        }
    } else cout << "Sem importações identificadas\n";
    cout << "\nPacote: " << root->package->name << '\n';
    if(!root->package->gensets.empty()) {
        cout << "\nGensets:\n";
        for(GensetNode* g : root->package->gensets) {
            cout << '\t' << g->name << '\n';
        }
    } else cout << "\tSem gensets identificados\n";
    if(!root->package->externalRelations.empty()) {
        cout << "\nRelações externas:\n";
        for(RelationNode* e : root->package->externalRelations) {
            cout << '\t' << e->relationName.value_or("[sem nome]") << '\n';
        }
    } else cout << "\tSem relações externas identificadas\n";
    for(ClassNode* c : root->package->classes) {
        // cout << '\t' << c->name << '\n';
        if(!c->internalRelations.empty()) {
            // cout << "\n\t\tRelações de " << c->name << ":\n";
            for(RelationNode* i : c->internalRelations) {
                cout << "\n\tRelação inline: "
                << "<<" << toString(i->stereotype) << ">> "
                << i->relationName.value_or("") << "\n";
                cout << "\t\t\t" 
                << c->name << " "
                << i->sourceCardinality.value_or("") << " "
                << i->targetCardinality.value_or("") << " "
                << i->targetClass
                << '\n';
            }
        }
    }
}