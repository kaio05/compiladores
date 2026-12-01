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
    cout << "\nImports:\n";
    for(PackageNode* p : root->imports) {
        cout << '\t' << p->name << '\n';
    }
    cout << "\nPacote:" << root->package->name << '\n';
    cout << "\nGensets:\n";
    for(GensetNode* g : root->package->gensets) {
        cout << '\t' << g->name << '\n';
    }
    cout << "\nRelações externas:\n";
    for(RelationNode* e : root->package->externalRelations) {
        cout << '\t' << e->relationName.value_or("[sem nome]") << '\n';
    }
    cout << "\nClasses:\n";
    for(ClassNode* c : root->package->classes) {
        cout << '\t' << c->name << '\n';
        if(!c->internalRelations.empty()) {
            cout << "\n\t\tRelações de " << c->name << ":\n";
            for(RelationNode* i : c->internalRelations) {
                cout << "\t\t\t" << i->targetClass << '\n';
            }
        }
    }
}