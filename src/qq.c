#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <CIriHelper_TermMap.h>
#include <CIriHelper_PrefixMap.h>
#include <CIriHelper_N3.h>
#include <hashtable.h>

#include "TurtleSerializer.h"

#define STARTSIZE 256
#define SIZEFACTOR 1.5

typedef bool (*ht_iterate_t) (void* key, void* value, void* user);

typedef struct s_PropertyList {
	size_t property_index;
	size_t object_index;
	struct s_PropertyList* rest;
} PropertyList;

typedef struct s_Value_s2po {
	size_t index;
	HashTable properties;
	size_t number_in_edges;
} Value_s2po;

typedef struct s_IndexList {
	size_t first;
	struct s_IndexList* rest;
} IndexList;

typedef struct s_SerializeData{
	TurtleSerializer* serializer;
	FILE* f;
	int err;
} SerializeData;

typedef struct s_TurtleSerializer {
	//subject to property object pair (only indices)
	HashTable s2po;
	TermList* termlist;
	PrefixMap* prefixes;
	char* nextline;
	char* inset;
	char* space;
	size_t index_rdf_type;
	size_t index_rdf_rest;
	size_t index_rdf_nil;
} TurtleSerializer;

static Value_s2po* TurtleSerializer_get_node_data(TurtleSerializer* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix);

static size_t hash_term(Term*, size_t);
static int compare_term(Term*, Term*, size_t);
static void fprintf_typedliteral(FILE*, const char* value, const char* suffix, PrefixMap*);
static void fprintf_langliteral(FILE* f, const char* value, const char* suffix);
static void fprintf_iri(FILE*, const char* iri, PrefixMap*);
static void fprintf_term_as_rdf(FILE*, Term* x, PrefixMap*);

static PropertyList* PropertyList_insert(PropertyList* oldlist, size_t pred_index, size_t obj_index);
static int write_term(Term* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix);
static int add_property(Value_s2po* subj_data, size_t pred_index, size_t obj_index);

static int write_Value_s2po(Value_s2po*, size_t index);
static int print_properties(FILE* f, Value_s2po* data, TurtleSerializer* serializer, size_t inset, const char* end);
static bool serialize_base_node(Term*, Value_s2po*, SerializeData*);
static int print_prefixes(FILE* f, TurtleSerializer* x);
bool iter_print_prefixes(const char* label, const char* iri, void* user);


TurtleSerializer* TurtleSerializer_new(){
	TurtleSerializer* ret = malloc(sizeof(TurtleSerializer));
	if(ret == NULL){
		fprintf(stderr, "CRITICAL ERROR malloc failed\n");
		return NULL;
	}
	ret->termlist = TermList_new_unsafe();
	ret->prefixes = PrefixMap_new_inverse();

	ht_setup(&(ret->s2po), sizeof(Term), sizeof(Value_s2po), STARTSIZE);
	ret->s2po.hash = (hash_t) hash_term;
	ret->s2po.compare = (comparison_t) compare_term;

	ret->nextline = malloc(sizeof("\n") + 1);
	ret->inset = malloc(sizeof("\t") + 1);
	ret->space = malloc(sizeof(" ") + 1);
	if(
			ret->termlist == NULL
			|| ret->prefixes == NULL
			|| ret->nextline == NULL
			|| ret->inset == NULL
			|| ret->space == NULL
	)
	{
		free_TurtleSerializer(ret);
		fprintf(stderr, "ERROR TurtleSerializer_new failed\n");
		return NULL;
	}
	strcpy(ret->inset, "\t");
	strcpy(ret->space, " ");
	strcpy(ret->nextline, "\n");
	return ret;
}


static size_t hash_term(Term* x, size_t){
	size_t byte;
	size_t hash = 5381;
	const char *tmp;
	hash = ((hash << 5) + hash) ^ x->type;
	if(x->value != NULL){
		tmp = x->value;
		while(*tmp != '\0'){
			hash = ((hash << 5) + hash) ^ *tmp;
			tmp++;
		}
	}
	if(x->suffix != NULL){
		tmp = x->suffix;
		while(*tmp != '\0'){
			hash = ((hash << 5) + hash) ^ *tmp;
			tmp++;
		}
	}
	return hash;
}


static int compare_term(Term* x, Term* y, size_t){
	int ret;
	ret = x->type - y->type;
	if (ret != 0) return ret;
	if(x->value==NULL || y->value ==NULL){
		if(x->value != y->value){
			return 1;
		}
	} else {
		ret = strcmp(x->value, y->value);
		if (ret != 0) return ret;
	}
	if(x->suffix==NULL || y->suffix ==NULL){
		if(x->suffix != y->suffix){
			return 1;
		}
	} else {
		ret = strcmp(x->suffix, y->suffix);
		if (ret != 0) return ret;
	}
	return 0;
}



int TurtleSerializer_set_prefix(TurtleSerializer* x, const char* label, const char* iri)
{
	int err;
	if(x==NULL) return 1;
	err = PrefixMap_set_prefix_a(x->prefixes, label, iri);
	return err;
}


int8_t TurtleSerializer_add(const char* subject, uint8_t subject_type,
                const char* predicate,
                const char* object, const char* object_suffix,
                uint8_t object_type,
                const char* graph_id, uint8_t graph_type,
                TurtleSerializer* x)
{
	int err;
	Value_s2po* subj_data, *pred_data, *obj_data;
	subj_data = TurtleSerializer_get_node_data(x, subject_type, subject, NULL);
	pred_data = TurtleSerializer_get_node_data(x, URI, predicate, NULL);
	obj_data = TurtleSerializer_get_node_data(x, object_type, object, object_suffix);
	if(subj_data == NULL || pred_data == NULL || obj_data == NULL) {
		fprintf(stderr, "ERROR get_node_data failed\n");
		return 1;
	}
	switch(add_property(subj_data, pred_data->index, obj_data->index)){
		case 0:
			obj_data->number_in_edges++;
		case -1: //re-added, no new edge
			return 0;
		case 1:
		default:
			fprintf(stderr, "ERROR add_property\n");
			return 1;
	}
}


static int add_property(Value_s2po* subj_data, size_t pred_index, size_t obj_index)
{
	int err;
	const int nullval = 0;
	HashTable new_indexset;
	HashTable* old_indexset;
	old_indexset = ht_lookup(&subj_data->properties, &pred_index);
	if(old_indexset != NULL){
		switch(ht_insert(old_indexset, &obj_index, &nullval)){
			case HT_UPDATED:
				return -1;
			case HT_INSERTED:
				return 0;
			case HT_ERROR:
				return 1;
		}
	} else {
		if(0 != ht_setup(&new_indexset, sizeof(size_t), 0, 5)){
			return 1;
		}
		if(0 != ht_insert(&new_indexset, &obj_index, &nullval)){
			ht_destroy(&new_indexset);
			return 1;
		}
		if(0 != ht_insert(&subj_data->properties, &pred_index,
				       			&new_indexset))
		{
			ht_destroy(&new_indexset);
			return 1;
		}
	}
	return 0;
}

static int write_Value_s2po(Value_s2po* new, size_t index){
	int err;
	new->number_in_edges = 0;
	new->index = index;
	err = ht_setup(&new->properties, sizeof(size_t), sizeof(HashTable), 5);
	//if(err != 0) return 1;
	return err;
}

static Value_s2po* TurtleSerializer_get_node_data(TurtleSerializer* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix)
{
	int err;
	int index;
	if(x == NULL || nodevalue == NULL) return NULL;
	Value_s2po* val;
	Value_s2po tmpval;
	Term *newterm;
	Term tmpkey = {
		.type = nodetype,
		.value = nodevalue,
		.suffix = nodesuffix,
	};
	val = ht_lookup(&(x->s2po), &tmpkey);
	if(val == NULL){
		index = TermList_add(x->termlist, nodetype, nodevalue, nodesuffix);
		if(index < 0){
			return NULL;
		}
		write_Value_s2po(&tmpval, index);
		newterm = TermList_get(x->termlist, index);

		err = ht_insert(&(x->s2po), newterm, &tmpval);
		if(err != 0){
			fprintf(stderr, "INTERNAL ERROR ht_insert failed\n");
			return NULL;
		}
		val = ht_lookup(&(x->s2po), &tmpkey);
		if(val == NULL){
			fprintf(stderr, "INTERNAL ERROR after ht_insert "
					"ht_lookup fails\n");
			return NULL;
		}
	}
	return val;
}


int TurtleSerializer_serialize_f(TurtleSerializer* x, FILE* f){
	if(x == NULL) return 1;
	SerializeData data = {
		.serializer = x,
		.f = f,
	};
	print_prefixes(f, x);
	fprintf(f, "%s", x->nextline);
	if(!ht_iterate(&x->s2po, &data, (ht_iterate_t) serialize_base_node)){
		return 0;
	} else {
		return 1;
	}
}

static int print_prefixes(FILE* f, TurtleSerializer* x){
	bool stopped;
	stopped = PrefixMap_iterate(x->prefixes, iter_print_prefixes, f);
	return 0;
}
bool iter_print_prefixes(const char* label, const char* iri, void* user){
	FILE* f = (FILE*) user;
	fprintf(f, "@prefix %s: <%s> .\n", label, iri);
	return true;
}


static void fprintf_iri(FILE *f, const char* iri, PrefixMap* m){
	if(0 != PrefixMap_print_compressed(m, f, iri)){
		fprintf(f, "<%s>", iri);
	}
}

static void fprintf_langliteral(FILE* f, const char* value, const char* suffix)
{
	fprintf(f, "\"");
	fprintf_as_n3(f, value, strlen(value));
	fprintf(f, "\"@");
	if(suffix != NULL){
		fprintf(f, "%s", suffix);
	}
}

static void fprintf_typedliteral(FILE* f, const char* value, const char* suffix, PrefixMap* m)
{
	fprintf(f, "\"");
	fprintf_as_n3(f, value, strlen(value));
	fprintf(f, "\"");
	if(suffix != NULL){
		fprintf(f, "^^", value);
		fprintf_iri(f, suffix, m);
	}
	//if (0 == strcmp("http://www.w3.org/2001/XMLSchema#integer")){
	//}
}

static void fprintf_term_as_rdf(FILE *f, Term* x, PrefixMap* m){
	switch(x->type){
		case URI:
			fprintf_iri(f, x->value, m);
			return;
		case BNODE:
			fprintf(f, "_:%s", x->value);
			return;
		case TYPEDLITERAL:
			fprintf_typedliteral(f, x->value, x->suffix, m);
			return;
		case LANGLITERAL:
			fprintf_langliteral(f, x->value, x->suffix);
			return;
	}
}

static void fprintf_subnode(FILE* f, TurtleSerializer* ser, Term* node, size_t n_inset);
static bool serialize_base_node(Term* key, Value_s2po* val, SerializeData* data){
	int err;
	TurtleSerializer* serializer = data->serializer;
	FILE* f = data->f;
	if(key->type == URI){
		if(ht_is_empty(&val->properties)){
			return true; //skip; not a subject in a triple
		} else {
			fprintf_term_as_rdf(f, key, serializer->prefixes);
		}
	} else if (key->type == BNODE){
		switch(val->number_in_edges){
			case 0:
				fprintf(f, "[]");
				break;
			case 1:
				return true; //Print as subnode instead
			default:
				fprintf_term_as_rdf(f, key, serializer->prefixes);

		}
	} else {
		return true; //skip not objects
	}
	err = print_properties(f, val, serializer, 1, ".");
	if(err != 0){
		data->err = err;
		return false;
	}
	fprintf(f, "%s", serializer->nextline);
	return true;
}

typedef struct s_ContextPrintProperties {
	FILE* f;
	bool first_pred;
	bool first_obj;
	TurtleSerializer* serializer;
	size_t inset;
} ContextPrintProperties;

static bool iter_print_properties(size_t* pred_index, HashTable* obj_index_set, ContextPrintProperties*);
static bool iter_print_objects(size_t* obj_index, void*, ContextPrintProperties*);
static int print_properties(FILE* f, Value_s2po* data, TurtleSerializer* serializer, size_t inset, const char* end)
{
	ContextPrintProperties user = {
		.f = f,
		.first_pred = true,
		.first_obj = true,
		.serializer = serializer,
		.inset = inset,
	};
	ht_iterate(&data->properties, &user, (ht_iterate_t) iter_print_properties);
	fprintf(f, "%s", end);
	return 0;
}

static bool iter_print_properties(size_t* pred_index, HashTable* obj_index_set, ContextPrintProperties* cntxt)
{
	FILE* f = cntxt->f;
	TurtleSerializer *serializer = cntxt->serializer;
	size_t inset = cntxt->inset;
	if(cntxt->first_pred){
		cntxt->first_pred = false;
	} else {
		fprintf(f, ";%s", serializer->nextline);
		for(size_t i=0; i<inset; i++){
			fprintf(f, "%s", serializer->inset);
		}
	}
	Term *prop = TermList_get(serializer->termlist, *pred_index);
	fprintf(f, "%s", serializer->space);
	fprintf_iri(f, prop->value, serializer->prefixes);
	fprintf(f, "%s", serializer->space);

	cntxt->first_obj = true;
	ht_iterate(obj_index_set, cntxt, (ht_iterate_t) iter_print_objects);
	fprintf(f, "%s", serializer->space);
	return true;
}
static bool iter_print_objects(size_t* obj_index, void*, ContextPrintProperties* cntxt)
{
	FILE* f = cntxt->f;
	TurtleSerializer *serializer = cntxt->serializer;
	size_t inset = cntxt->inset;
	if(cntxt->first_obj){
		cntxt->first_obj = false;
	} else {
		fprintf(f, ",%s", serializer->space);
	}
	Term *obj = TermList_get(serializer->termlist, *obj_index);
	if(obj == NULL){
		fprintf(stderr, "ERROR TurtleSerializer(iter_print_objects)\n");
		return false;
	}
	if(obj->type == BNODE){
		fprintf_subnode(f, serializer, obj, inset+1);
	} else {
		fprintf_term_as_rdf(f, obj, serializer->prefixes);
	}
	return true;
}

static void fprintf_subnode(FILE* f, TurtleSerializer* ser, Term* node, size_t n_inset){
	int err;
	Value_s2po* val = TurtleSerializer_get_node_data(ser, node->type, node->value, node->suffix);
	if(val->number_in_edges > 1){
		fprintf_term_as_rdf(f, node, ser->prefixes);
	} else {
		fprintf(f, "[");
		err = print_properties(f, val, ser, n_inset, "]");
		//TODO ignore err?
	}
}


char* TurtleSerializer_serialize(TurtleSerializer* x){
	int err;
	char* buf = NULL;
	size_t buf_size = 0;
	FILE* f = open_memstream(&buf, &buf_size);
	err = TurtleSerializer_serialize_f(x, f);
	fclose(f);
	if(err == 0){
		return buf;
	} else {
		free(buf);
		return NULL;
	}
}


void free_TurtleSerializer(TurtleSerializer* x){
	if(x == NULL) return;
	ht_destroy(&(x->s2po));
	free(x->nextline);
	free(x->inset);
	free(x->space);
	free_TermList(x->termlist);
	free_PrefixMap(x->prefixes);
	free(x);
}
