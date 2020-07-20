#ifndef BMC_h
#define BMC_h

#include <stdio.h>
#include <unistd.h>
#include <getopt.h>
#include <stdlib.h>
#include <iostream>
#include <chrono>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>

//=== Type Definitions ===
struct settings
{
	int k;
	bool interpolant;
	char* input_file;
	char* output_file;

};

struct latch
{
  int q;
  int q_prime;
};

struct and_gate
{
  int o;
  int i1;
  int i2;
};

//=== Prototypes ===
/**
 * @brief prints usage to stderr and terminates program
 */
static void usage();

/**
* @brief Parse command line options
* @param argc The argument counter
* @param argv The argument vector
*/
static void parse_args(int argc, char **argv);


int parse_aiger(char* input_file, std::vector<int> &inputs, std::vector<latch> &latches, int &output, std::vector<and_gate> &and_gates);


#endif