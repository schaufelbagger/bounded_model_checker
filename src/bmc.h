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
#include <algorithm>    // std::sort
#include <regex>
#include <ctime>
//#include <boost/algorithm/string.hpp>

//=== Type Definitions ===

#define TRUE_STR "1 -1"
#define FALSE_STR "1\n-1"

struct settings
{
	int k;
	bool interpolant;
	std::string input_file;
	std::string minisat_input_file;
	std::string minisat_output_file;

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

struct literal
{
  int l;
  bool neg;
  //bool is_true = false;
  //bool is_false = false;
  bool operator==(const literal &other) const { // const-methode
     if(l==other.l && neg == other.neg)
        return true;
     return false;
  }
  bool operator!=(const literal &other) const { // const-methode
     if(l!=other.l || neg != other.neg)
        return true;
     return false;
  }
};

typedef std::pair<int,std::string> aiger_dimacs_pair;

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

std::string not_str(std::string var);
void found_solution(bool ok);

int parse_aiger(std::string input_file, std::vector<int> &inputs, std::vector<latch> &latches, int &output, std::vector<and_gate> &and_gates);

int init_formula(std::string& formula, std::vector<int> inputs, std::vector<latch> latches);
int safety_property_formula(std::string& formula, int max_var_index, int k, int output);
int and_gates_formula(std::string& formula, int max_var_index, int current_k, std::vector<and_gate> and_gates);
int latch_formula(std::string& formula, int max_var_index, int current_k, std::vector<latch> latches);

std::string get_minisat(std::string formula_str);
bool check_minisat_result(std::string result, std::string& minisat_cmd_response);

//part 2
std::string get_minisat_proof_tree(std::string& minisat_cmd_response);
int formula_str_to_struct(std::string str, std::vector<std::vector<literal>>& internal);
void print_internal(std::vector<std::vector<literal>>& internal);
std::string internal_to_dimacs(std::vector<std::vector<literal>>& internal);
int state_substitution(int max_var_index, std::vector<std::vector<literal>>& internal);
std::vector<std::vector<literal>> disjunct_internal(std::vector<std::vector<literal>> left, std::vector<std::vector<literal>> right, bool remove_duplicates);
std::vector<std::vector<literal>> conjunct_internal(std::vector<std::vector<literal>> left, std::vector<std::vector<literal>> right);
std::vector<std::vector<literal>> negate_internal(std::vector<std::vector<literal>> internal);
std::vector<std::vector<literal>> cleanup_internal(std::vector<std::vector<literal>> internal);

#endif