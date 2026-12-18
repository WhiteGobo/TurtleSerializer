#include <stdlib.h>
#include <stdio.h>
#include <getopt.h>
#include <regex.h>

#include "TurtleSerializer.h"
#include <CInterfaceOxTTL.h>
//#include <NQuadsRDF.h>

static char *premisefile = NULL;
static char *conclusionfile = NULL;

static int parse_args(int argc, char *argv[]);
char* serialize_premise();
static char* load_input_into_memory(const char* filepath);

static bool is_output_valid(const char* output);
static int8_t print_triple(
                const char* subject, uint8_t subject_type,
                const char* predicate,
                const char* object, const char* object_suffix,
                uint8_t object_type,
                const char* graphid, uint8_t graph_type,
                void* user);

const char* prefixes[] = {
	"ex", "http://example.org/",
	"rdf", "http://www.w3.org/1999/02/22-rdf-syntax-ns#",
	"xsd", "http://www.w3.org/2001/XMLSchema#",
	"foaf", "http://xmlns.com/foaf/0.1/",
	NULL, NULL,
};

int main(int argc, char *argv[]){
	int err;
	char* output;
	err = parse_args(argc, argv);
	if (err != 0){
		exit(EXIT_FAILURE);
	}
	output = serialize_premise();
	if(output == NULL){
		fprintf(stderr, "No output produced\n");
		exit(EXIT_FAILURE);
	}
	fprintf(stderr, "output was:\n%s\n", output);
	if(!is_output_valid(output)){
		fprintf(stderr, "output not valid\n");
		free(output);
		exit(EXIT_FAILURE);
	}
	free(output);
	exit(EXIT_SUCCESS);
}

static bool is_output_valid(const char* output){
	int err;
	TTLConfig* config = NULL;
	err = parse_ttl(output, print_triple, NULL, config);
	return err == 0;
}

char* serialize_premise(){
	int err;
	char* ret;
	TTLConfig* config = NULL;
	TurtleSerializer* ser = TurtleSerializer_new();
	if(ser == NULL){
		fprintf(stderr, "TurtleSerializer_new failed\n");
		return NULL;
	}
	for(size_t i=0; prefixes[i*2]!=NULL; i++){
		fprintf(stderr, "add prefix: %s->%s\n",
				prefixes[i*2], prefixes[i*2+1]);
		err = TurtleSerializer_set_prefix(ser,
				prefixes[i*2], prefixes[i*2+1]);
		if(err != 0){
			free_TurtleSerializer(ser);
			fprintf(stderr, "Failed adding prefix\n");
			return NULL;
		}
	}
	char* input = load_input_into_memory(premisefile);
	if (input == NULL){
		return NULL;
	}
	err = parse_ttl(input, (TripleHandler*) TurtleSerializer_add, ser, config);
	free(input);
	if(err != 0){
		free_TurtleSerializer(ser);
		fprintf(stderr, "Parsing returned error\n");
		return NULL;
	}
	ret = TurtleSerializer_serialize(ser);
	free_TurtleSerializer(ser);
	if(ret == NULL){
		fprintf(stderr, "TurtleSerializer_serialize returned NULL\n");
	}
	return ret;
}

static struct option parse_options[] = {
	{"premise", required_argument, NULL, 'i'},
	{"conclusion", required_argument, NULL, 'o'},
        {NULL, 0, NULL, 0}
};

static int parse_args(int argc, char *argv[]){
	int err = 0;
	int c = 0;
	int option_index;
	while(c != -1){
		c = getopt_long(argc, argv, "",
				parse_options, &option_index);
		switch(c){
			case -1: //end of arguments
				break;
			case 'i':
				premisefile = optarg;
				break;
			case 'o':
				conclusionfile = optarg;
				break;
			default:
				fprintf(stderr, "unrecognized argument\n");
				err = 1;
				break;
		}
	}
	if (premisefile == NULL){
		fprintf(stderr, "no premisepath given\n");
		err = 1;
	}
	//if (conclusionfile == NULL){
	//	fprintf(stderr, "no conclusionpath given\n");
	//	err = 1;
	//}
	return err;
}


static char* load_input_into_memory(const char* filepath){
	char *ret;
	long fsize;
	FILE *f = fopen(filepath, "rb");
	if (f == NULL){
		fprintf(stderr, "Failed to open file %s\n", filepath);
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	fsize = ftell(f);
	rewind(f);
	ret = malloc(fsize + 1);
	fread(ret, fsize, 1, f);
	ret[fsize] = 0;
	fclose(f);
	return ret;
}

static int8_t print_triple(
                const char* subject, uint8_t subject_type,
                const char* predicate,
                const char* object, const char* object_suffix,
                uint8_t object_type,
                const char* graphid, uint8_t graph_type,
                void* user)
{
	fprintf(stderr, "%s %s %s .\n", subject, predicate, object);
	return 0;
}
