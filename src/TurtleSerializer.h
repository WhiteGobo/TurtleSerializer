#pragma once

#include <stdint.h>

#ifndef RDF_TERMTYPE_DEFINED
#define RDF_TERMTYPE_DEFINED
typedef enum {
        URI = 0,
        BNODE = 1,
        TYPEDLITERAL = 2,
        LANGLITERAL = 3
} TERMTYPE;
#endif

typedef struct s_TurtleSerializer TurtleSerializer;

#ifdef __cplusplus
//namespace: CInterfaceOxJsonld
extern "C" {
#endif

TurtleSerializer* TurtleSerializer_new();
int TurtleSerializer_add_prefix(TurtleSerializer*, const char* label, const char* iri);
int8_t TurtleSerializer_add(const char* subject, uint8_t subject_type,
                const char* predicate,
                const char* object, const char* object_suffix,
                uint8_t object_type,
                const char* graph_id, uint8_t graph_type,
                TurtleSerializer*);
char* TurtleSerializer_serialize(TurtleSerializer*);
int TurtleSerializer_serialize_f(TurtleSerializer*, FILE*);
void free_TurtleSerializer(TurtleSerializer*);


#ifdef __cplusplus
}
#endif
