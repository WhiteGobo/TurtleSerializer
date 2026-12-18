#include <stdlib.h>
#include <stdio.h>
#include <getopt.h>
#include <string.h>

#include "TurtleSerializer.h"

static int parse_args(int argc, char *argv[]);
static bool test00();

int main(int argc, char *argv[]){
	int err;
	err = parse_args(argc, argv);
	if(err != 0){
		exit(EXIT_FAILURE);
	}
	exit(EXIT_SUCCESS);
}


static bool test00(){
	bool ret;
	int err;
	TurtleSerializer* ser = TurtleSerializer_new();
	char* tmp;
	if(ser == NULL) return false;
	err = TurtleSerializer_add("http://example.com/a", URI,
			"http:example.com/p",
			"testing forced replacement test\n", NULL,
			TYPEDLITERAL,
			NULL, BNODE, ser);
	tmp = TurtleSerializer_serialize(ser);
	free_TurtleSerializer(ser);

	fprintf(stderr, "after serializing %s", tmp);
	if (strstr(tmp, "test\n")){
		ret = false;
		fprintf(stderr, "found \\n as character in output\n");
	} else {
		ret = true;
	}
	free(tmp);
	return ret;
}

static struct option parse_options[] = {
	{"test00", no_argument, NULL, '0'},
        {NULL, 0, NULL, 0}
};

static int parse_args(int argc, char *argv[]){
	int err = 0;
	int c = 0;
	int option_index;
	const char* tmp;
	while(c != -1){
		c = getopt_long(argc, argv, "",
				parse_options, &option_index);
		switch(c){
			case -1: //end of arguments
				break;
			case '0':
				if(!test00()){
					err = 1;
				}
				break;
			default:
				fprintf(stderr, "unrecognized argument\n");
				err = 1;
				break;
		}
	}
	return err;
}
