#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <CIriHelper_TermMap.h>
#include <hashtable.h>

#include "TurtleSerializer.h"

#define STARTSIZE 256
#define SIZEFACTOR 1.5

typedef bool (*ht_iterate_t) (void* key, void* value, void* user);

typedef struct s_Term {
	size_t type; //TERMTYPE
	char* value;
	char* suffix;
} Term;
typedef struct s_TermConst {
	size_t type; //TERMTYPE
	const char* value;
	const char* suffix;
} TermConst;

typedef struct s_PropertyList {
	size_t property_index;
	size_t object_index;
	struct s_PropertyList* rest;
} PropertyList;

typedef struct s_Value_s2po {
	size_t index;
	PropertyList* properties;
	size_t number_in_edges;
} Value_s2po;

typedef struct s_SerializeData{
	TurtleSerializer* serializer;
	FILE* f;
	int err;
} SerializeData;

typedef struct s_TurtleSerializer {
	//subject to property object pair (only indices)
	HashTable s2po;
	Term* termlist;
	size_t termlist_len;
	size_t next_index;
	char* nextline;
	char* inset;
	char* space;
} TurtleSerializer;

static void release_Term(Term*);
static bool TurtleSerializer_resize_termlist(TurtleSerializer*);

static Value_s2po* TurtleSerializer_get_node_data(TurtleSerializer* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix);

static size_t hash_term(Term*, size_t);
static int compare_term(Term*, Term*, size_t);

static PropertyList* PropertyList_insert(PropertyList* oldlist, size_t pred_index, size_t obj_index);
static int write_term(Term* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix);


TurtleSerializer* TurtleSerializer_new(){
	TurtleSerializer* ret = malloc(sizeof(TurtleSerializer));
	if(ret == NULL){
		fprintf(stderr, "CRITICAL ERROR malloc failed\n");
		return NULL;
	}
	ret->next_index = 0;
	ret->termlist_len = STARTSIZE;
	ret->termlist = malloc(sizeof(Term) * STARTSIZE);
	if(ret->termlist == NULL){
		free(ret);
		fprintf(stderr, "CRITICAL ERROR malloc failed\n");
		return NULL;
	}

	ht_setup(&(ret->s2po), sizeof(Term), sizeof(Value_s2po), STARTSIZE);
	ret->s2po.hash = (hash_t) hash_term;
	ret->s2po.compare = (comparison_t) compare_term;

	ret->nextline = malloc(sizeof("\n") + 1);
	ret->inset = malloc(sizeof("\t") + 1);
	ret->space = malloc(sizeof(" ") + 1);
	if(ret->nextline != NULL){
		strcpy(ret->nextline, "\n");
	}
	if(ret->inset != NULL){
		strcpy(ret->inset, "\t");
	}
	if(ret->space != NULL){
		strcpy(ret->space, " ");
	}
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



int TurtleSerializer_set_prefix(TurtleSerializer*, const char* label, const char* iri)
{
	fprintf(stderr, "TurtleSerializer_add_prefix not implemented\n");
	return 1;
}


int8_t TurtleSerializer_add(const char* subject, uint8_t subject_type,
                const char* predicate,
                const char* object, const char* object_suffix,
                uint8_t object_type,
                const char* graph_id, uint8_t graph_type,
                TurtleSerializer* x)
{
	Value_s2po* subj_data, *pred_data, *obj_data;
	subj_data = TurtleSerializer_get_node_data(x, subject_type, subject, NULL);
	pred_data = TurtleSerializer_get_node_data(x, URI, predicate, NULL);
	obj_data = TurtleSerializer_get_node_data(x, object_type, object, object_suffix);
	if(subj_data == NULL || pred_data == NULL || obj_data == NULL) {
		return 1;
	}
	subj_data->properties = PropertyList_insert(subj_data->properties, pred_data->index, obj_data->index);
	obj_data->number_in_edges++;
	if(subj_data->properties == NULL){
		return 1;
	} else {
		return 0;
	}
}

static PropertyList* PropertyList_insert(PropertyList* oldlist, size_t pred_index, size_t obj_index){
	PropertyList *new = malloc(sizeof(PropertyList));
	if(new == NULL){
		return NULL;
	}
	new->property_index = pred_index;
	new->object_index = obj_index;
	new->rest = oldlist;
	return new;
}


static bool TurtleSerializer_resize_termlist(TurtleSerializer* x){
	if(x == NULL) return false;
	size_t new_size = x->termlist_len * SIZEFACTOR + 1;
	Term* newlist = malloc(sizeof(Term) * new_size);
	if(newlist == NULL){
		return false;
	}
	memcpy(newlist, x->termlist, sizeof(Term) * x->termlist_len);
	free(x->termlist);
	x->termlist = newlist;
	x->termlist_len = new_size;
	return true;
}


static Value_s2po* TurtleSerializer_get_node_data(TurtleSerializer* x, uint8_t nodetype, const char* nodevalue, const char* nodesuffix)
{
	int err;
	if(x == NULL || nodevalue == NULL) return NULL;
	Value_s2po* val;
	Value_s2po tmpval = {
		.properties = NULL,
		.number_in_edges = 0,
	};
	Term *newterm;
	TermConst tmpkey = {
		.type = nodetype,
		.value = nodevalue,
		.suffix = nodesuffix,
	};
	val = ht_lookup(&(x->s2po), &tmpkey);
	if(val == NULL){
		if(x->termlist_len <= x->next_index){
			if(!TurtleSerializer_resize_termlist(x)){
				return NULL;
			}
		}
		tmpval.index = x->next_index;
		newterm = &x->termlist[x->next_index];
		x->next_index++;
		if(0 != write_term(newterm, nodetype, nodevalue, nodesuffix)){
			return NULL;
		}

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

static int write_term(Term* newterm, uint8_t nodetype, const char* nodevalue, const char* nodesuffix)
{
	newterm->type = nodetype;
	newterm->value = malloc(strlen(nodevalue) + 1);
	strcpy(newterm->value, nodevalue);
	switch(nodetype){
		case URI:
		case BNODE:
			newterm->suffix = NULL;
			break;
		default:
			if(nodesuffix != NULL){
				newterm->suffix = malloc(strlen(nodesuffix)+1);
				strcpy(newterm->suffix, nodesuffix);
			} else {
				newterm->suffix = NULL;
			}
	}
	return 0;
}


static bool serialize_base_node(Term*, Value_s2po*, SerializeData*);
int TurtleSerializer_serialize_f(TurtleSerializer* x, FILE* f){
	if(x == NULL) return 1;
	SerializeData data = {
		.serializer = x,
		.f = f,
	};
	if(!ht_iterate(&x->s2po, &data, (ht_iterate_t) serialize_base_node)){
		return 0;
	} else {
		return 1;
	}
}


static void fprintf_iri(FILE *f, const char* iri){
	fprintf(f, "<%s>", iri);
}


static void fprintf_term_as_rdf(FILE *f, Term* x){
	switch(x->type){
		case URI:
			fprintf_iri(f, x->value);
			return;
		case BNODE:
			fprintf(f, "_:%s", x->value);
			return;
		case TYPEDLITERAL:
			if(x->suffix == NULL){
				fprintf(f, "\"%s\"", x->value);
			} else {
				fprintf(f, "\"%s\"^^", x->value);
				fprintf_iri(f, x->suffix);
			}
			return;
		case LANGLITERAL:
			fprintf(f, "\"%s\"@", x->value);
			if(x->suffix != NULL){
				fprintf(f, "%s", x->suffix);
			}
			return;
	}
}

static void fprintf_subnode(FILE* f, TurtleSerializer* ser, Term* node, size_t n_inset);
static int print_properties(FILE* f, PropertyList* properties, TurtleSerializer* serializer, const char* end);
static bool serialize_base_node(Term* key, Value_s2po* val, SerializeData* data){
	int err;
	TurtleSerializer* serializer = data->serializer;
	FILE* f = data->f;
	if(key->type == URI){
		if (val->properties != NULL) {
			fprintf_term_as_rdf(f, key);
		} else {
			return true;
		}
	} else if (key->type == BNODE){
		fprintf(stderr, "print bnode? %s\n", key->value);
		fprintf(stderr, "number in edges %d\n", val->number_in_edges);
		switch(val->number_in_edges){
			case 0:
				fprintf(f, "[]");
				break;
			case 1:
				fprintf(stderr, "Skip print as subnode\n");
				return true; //Print as subnode instead
			default:
				fprintf_term_as_rdf(f, key);

		}
	} else {
		return true; //skip not objects
	}
	err = print_properties(f, val->properties, serializer, ".");
	if(err != 0){
		data->err = err;
		return false;
	}
	fprintf(f, "%s", serializer->nextline);
	return true;
}

static int print_properties(FILE*f, PropertyList* properties, TurtleSerializer* serializer, const char* end){
	for(PropertyList* x=properties; x!= NULL; x=x->rest){
		size_t pi = x->property_index;
		size_t oi = x->object_index;
		Term prop = serializer->termlist[pi];
		Term *obj = &serializer->termlist[oi];
		fprintf(f, "%s", serializer->space);
		fprintf_iri(f, prop.value);
		fprintf(f, "%s", serializer->space);
		if(obj->type == BNODE){
			fprintf_subnode(f, serializer, obj, 1);
		} else {
			fprintf_term_as_rdf(f, obj);
		}
		fprintf(f, "%s", serializer->space);
		if(x->rest != NULL){
			fprintf(f, ";");
		} else if (end != NULL){
			fprintf(f, "%s", end);
		}
		if(x->rest != NULL){
			fprintf(f, "%s", serializer->nextline);
		}
	}
	return 0;
}

static void fprintf_subnode(FILE* f, TurtleSerializer* ser, Term* node, size_t n_inset){
	int err;
	Value_s2po* val = TurtleSerializer_get_node_data(ser, node->type, node->value, node->suffix);
	if(val->number_in_edges > 1){
		fprintf_term_as_rdf(f, node);
	} else {
		fprintf(f, "[");
		err = print_properties(f, val->properties, ser, "]");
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
	for(size_t i=0; i<x->next_index; i++){
		release_Term(&x->termlist[i]);
	}
	free(x->termlist);
	free(x);
}

static void release_Term(Term* x){
	free(x->value);
	free(x->suffix);
}
