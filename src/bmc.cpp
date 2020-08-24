#include <bmc.h>

#define BEGIN_MINISAT_PROOF_DELIMITER "Checking proof..."
#define END_MINISAT_PROOF_DELIMITER "Final clause: <empty>"

//=== Global Variables ===
static const char* progname = "bmc"; /* default name */

static struct settings preferences;

//char const *log_format = "%s;%s;%d;%d;%.20Lf;%.20Lf;%.20Lf\n";

const char  * short_opt = "hk:pi:j:o:";

static struct option long_opt[] =
	{
		{"help", no_argument,       NULL, 'h'},
		{"steps", optional_argument, NULL, 'k'},
		{"interpolant", no_argument , NULL, 'p'},
		{"input-file", required_argument , NULL, 'i'},
		{"minisat-input-file", optional_argument , NULL, 'j'},
		{"minisat-output-file", optional_argument , NULL, 'o'},
		{NULL, 0,  NULL, 0  }
	};

//=== Funktions ===

//#define ENDEBUG
#ifdef ENDEBUG
#define DEBUG(...) do { fprintf(stderr, __VA_ARGS__); } while(0)
#else
#define DEBUG(...)
#endif

static void usage()
{
	fprintf(stderr,"USAGE: %s -k <number of steps> [-i <input-file>] [-o output-file] \n",progname);
	fprintf(stderr,"Parameters:\n");
	printf("--steps \t\t-k \t Number of steps\n");
	printf("--interpolant \t\t-p \t if the interpolant should be calculated\n");
	printf("--input-file \t\t-i \t file to be checked\n");
	printf("--minisat-input-file \t\t-j \t file where the DIMACS shall be stored\n");
	printf("--minisat-output-file \t\t-o \t file where the minisat output shall be stored\n");


	exit(EXIT_FAILURE);
}

literal make_literal(int l, bool neg) {literal p = {l, neg}; return p;}

void found_solution(bool ok)
{
	if(ok)
	{
		printf("OK\n");
		exit(EXIT_SUCCESS);
	}else{
		printf("FAIL\n");
		exit(EXIT_SUCCESS);
	}
}

std::string not_str(std::string var)
{
	if(var.at(0) == '-')
	{
		var = var.substr(1);
	}else
	{
		var = "-" + var;
	}
	return var;
}

bool aiger_dimacs_comperator ( const aiger_dimacs_pair& l, const aiger_dimacs_pair& r)
{ 
	return l.first < r.first; 
}
bool internal_clause_comperator ( const literal& l, const literal& r)
{ 
	return l.l < r.l; 
}

bool internal_comperator(const std::vector<literal>& l, const std::vector<literal>& r)
{
	return l.size() < r.size();
}

static void parse_args(int argc, char **argv)
{
    int c;

    if (argv[0] && argv[0][0])
    {
        progname = argv[0];
    }
    if (argc < 2) {
        fprintf (stderr,"Too few parameters in %s\n",progname);
        usage();
    }
	// asume default values
	preferences.k = 0;
	preferences.interpolant = false;
	preferences.minisat_input_file = "./minisat_input.txt";
	preferences.minisat_output_file = "./minisat_output.txt";

	while((c = getopt_long(argc, argv, short_opt, long_opt, NULL)) != -1)
	{
		switch(c)
		{
			case -1:       /* no more arguments */
			case 0:        /* long options toggles */
			break;
			case 'k':
				preferences.k = atoi(optarg);
				if(preferences.k < 0)
				{
					fprintf (stderr,"parameter k is smaller than 0\n");
					exit(EXIT_FAILURE);
				}
				//printf("argument:k, value:%d\n", preferences.k);
				break;
			case 'p':
				preferences.interpolant = true;
				break;
			case 'i':
				preferences.input_file = optarg;
				break;
			case 'j':
				preferences.minisat_input_file = optarg;
				break;
            case 'o':
				preferences.minisat_output_file = optarg;
				break;
			case ':':
			case '?':
				fprintf(stderr, "Try `%s --help' for more information.\n",progname);
				exit(EXIT_FAILURE);
			case 'h':
				usage();
			default:
				fprintf(stderr, "%s: invalid option -- %c\n", progname, c);
				fprintf(stderr, "Try %s --help' for more information.\n", progname);
				exit(EXIT_FAILURE);
		};
	};
}

int parse_aiger(std::string input_file, std::vector<int> &inputs, std::vector<latch> &latches, int &output, std::vector<and_gate> &and_gates)
{
	std::ifstream infile(input_file);
	std::string line;
	int m,i,l,o,a;
	int cnt;

	std::getline(infile, line);

	std::istringstream iss(line);
	// remove agg text at beginning of the file
	iss.seekg(3,iss.beg);

	if (!(iss >> m >> i >> l >> o >> a )) { fprintf(stderr, "%s: aiger file format error at header\n", progname);	exit(EXIT_FAILURE); }
	DEBUG("m: %d, i: %d, l: %d, o: %d, a: %d\n" ,m,i,l,o,a);

	//reserve space for vectors
	inputs.reserve(i);
	latches.reserve(l);
	and_gates.reserve(a);

	//get inputs
	for (cnt = 0; cnt <i; cnt++)
	{
		int cur_input;
		iss.seekg(0,iss.beg);
		std::getline(infile, line);
		iss.str(line);
		//printf("cnt: %d\n",cnt);
		//std::cout << iss.str() << '\n';
		if (!(iss >> cur_input)) { fprintf(stderr, "%s: aiger file format error at inputs\n", progname);	exit(EXIT_FAILURE); }
		inputs.push_back(cur_input);
	}

	//get latches
	for (cnt = 0; cnt <l; cnt++)
	{
		struct latch cur_latch;
		iss.seekg(0,iss.beg);
		std::getline(infile, line);
		iss.str(line);
		if (!(iss >> cur_latch.q >> cur_latch.q_prime)) { fprintf(stderr, "%s: aiger file format error at latches\n", progname);	exit(EXIT_FAILURE); }
		latches.push_back(cur_latch);
	}

	iss.seekg(0,iss.beg);
	std::getline(infile, line);
	iss.str(line);
	if (!(iss >> output)) { fprintf(stderr, "%s: aiger file format error\n", progname);	exit(EXIT_FAILURE); }

	//get and gates
	for (cnt = 0; cnt <a; cnt++)
	{
		struct and_gate cur_and;
		iss.seekg(0,iss.beg);
		std::getline(infile, line);
		iss.str(line);
		if (!(iss >> cur_and.o >> cur_and.i1 >> cur_and.i2)) { fprintf(stderr, "%s: aiger file format error\n", progname);	exit(EXIT_FAILURE); }
		and_gates.push_back(cur_and);
	}

	return m;
}

int init_formula(std::string& formula, std::vector<int> inputs, std::vector<latch> latches)
{
	int clauses = 0;
	// initialise latches to zero
	// latch Q is always even
	// -Q
	for(auto const& current_latch: latches) {
		if(current_latch.q != 0)
		{
			formula.append(not_str(std::to_string(current_latch.q/2)) + " 0\n");
			clauses ++;
		}
	}
	return clauses;
}

int safety_property_formula(std::string& formula, int max_var_index, int k, int output)
{
	//e0 v e1 v e2 v...v ek
	for (int i=k; i <= k; i++)
	{
		if (output %2 == 0)
		{
			formula.append(std::to_string((output/2) + max_var_index * i) + " " );
		}else
		{
			formula.append("-" + std::to_string(((output-1)/2)+ max_var_index * i) + " " );
		}
	}
	formula.append("0\n");
	return 0;
}

int and_gates_formula(std::string& formula, int max_var_index, int current_k, std::vector<and_gate> and_gates)
{
	int clauses = 0;
	for(auto const& current_and_gate: and_gates) {
		std::string o,i1,i2;
		o = std::to_string((current_and_gate.o/2) + max_var_index * (current_k));
		i1 = current_and_gate.i1 % 2 == 0 ? std::to_string((current_and_gate.i1/2) + max_var_index * (current_k)) : not_str(std::to_string(((current_and_gate.i1-1)/2) + max_var_index * (current_k)));
		i2 = current_and_gate.i2 % 2 == 0 ? std::to_string((current_and_gate.i2/2) + max_var_index * (current_k)) : not_str(std::to_string(((current_and_gate.i2-1)/2) + max_var_index * (current_k)));

		// check for constants
		// check false
		// -O
		if(current_and_gate.i1 == 0 || current_and_gate.i2 == 0 || current_and_gate.o == 0)
		{
			formula.append(not_str(o) + " 0\n" );
			clauses = clauses + 1;
			continue;
		}
		// I1 and I2 are true
		// O
		else if((current_and_gate.i1 == 1 && current_and_gate.i2 == 1) || (current_and_gate.o == 1))
		{
			formula.append(o + " 0\n" );
			clauses = clauses + 1;
			continue;
		}
		// I1 is true
		// (¬I2 ∨ O) ∧ (¬O ∨ I2) 		
		else if(current_and_gate.i1 == 1)
		{
			if(current_and_gate.o < current_and_gate.i2)
			{
				formula.append(o + " " + not_str(i2) + " 0\n" );
				formula.append(not_str(o) + " " + i2 + " 0\n" );
			}else{
				formula.append(not_str(i2) + " " + o + " 0\n" );
				formula.append(i2 + " " + not_str(o) + " 0\n" );
			}
			
			clauses = clauses + 2;
			continue;
		}
		// I2 is true
		// (¬I1 ∨ O) ∧ (¬O ∨ I1) 
		else if(current_and_gate.i2 == 1)
		{
			if(current_and_gate.o < current_and_gate.i1)
			{
				formula.append(o + " " + not_str(i1) + " 0\n" );
				formula.append(not_str(o) + " " + i1 + " 0\n" );
			}else{
				formula.append(not_str(i1) + " " + o + " 0\n" );
				formula.append(i1 + " " + not_str(o) + " 0\n" );
			}
			clauses = clauses + 2;
			continue;
		}
		// simple and gate
		// O ↔ (I1 ∧ I2)
		// (¬I1 ∨ ¬I2 ∨ O) ∧ (¬O ∨ I1) ∧ (¬O ∨ I2) 
		else
		{
			std::vector<aiger_dimacs_pair> to_sort = {std::make_pair(current_and_gate.o,o), std::make_pair(current_and_gate.i1,not_str(i1)), std::make_pair(current_and_gate.i2,not_str(i2))};
			std::sort (to_sort.begin(), to_sort.end(), aiger_dimacs_comperator);
			formula.append(to_sort[0].second + " " + to_sort[1].second + " " + to_sort[2].second + " 0\n" );
			current_and_gate.o < current_and_gate.i1 ? formula.append(not_str(o) + " " + i1 + " 0\n" ) : formula.append(i1 + " " + not_str(o) + " 0\n" );
			current_and_gate.o < current_and_gate.i2 ? formula.append(not_str(o) + " " + i2 + " 0\n" ) : formula.append(i2 + " " + not_str(o) + " 0\n" );
			clauses = clauses + 3;
		}
	}
	return clauses;
}

int latch_formula(std::string& formula, int max_var_index, int current_k, std::vector<latch> latches)
{
	int clauses = 0;
	if (current_k == 0)
	{
		return 0;
	}

	for(auto const& current_latch: latches) {
		std::string q,q_prime;
		q = std::to_string((current_latch.q/2) + max_var_index * (current_k));
		q_prime = current_latch.q_prime % 2 == 0 ? std::to_string((current_latch.q_prime/2) + max_var_index * (current_k-1)) : not_str(std::to_string(((current_latch.q_prime-1)/2) + max_var_index * (current_k-1)));

		// check for constants
		// Q' false
		// -Q
		if(current_latch.q_prime == 0)
		{
			formula.append(not_str(q) + " 0\n" );
			clauses = clauses + 1;
			continue;
		}
		// Q' true
		// Q
		else if(current_latch.q_prime == 1 )
		{
			formula.append(q + " 0\n" );
			clauses = clauses + 1;
			continue;
		}
		// Q ↔ Q'
		// (¬Q' ∨ Q) ∧ (¬Q ∨ Q')
		else
		{
			if ((current_latch.q/2) + max_var_index * (current_k) < (current_latch.q_prime/2) + max_var_index * (current_k-1))
			{
				formula.append(q + " " + not_str(q_prime) + " 0\n" );
				formula.append(not_str(q) + " " + q_prime + " 0\n" );
			}else
			{
				formula.append(not_str(q_prime) + " " + q + " 0\n" );
				formula.append(q_prime + " " + not_str(q) + " 0\n" );
			}
			
			clauses = clauses + 2;
		}
	}
	return clauses;
}

std::string get_minisat(std::string formula_str, std::string& minisat_cmd_response)
{
		std::ofstream minisat_input;
		std::ifstream minisat_output;
		minisat_cmd_response = "";
		std::string cmd;
		if(preferences.interpolant)
		{
			cmd = ("./minisat/minisat " + std::string(preferences.minisat_input_file) + " -r " + std::string(preferences.minisat_output_file) + " -c" );
		}else{
			cmd = ("./minisat/minisat " + std::string(preferences.minisat_input_file) + " -r " + std::string(preferences.minisat_output_file) );
		}
		
		FILE* pipe;
		char buffer[128];
		std::string result = "";

		std::stringstream streambuffer;

		//DEBUG("formula:\n%s", formula_str.c_str());
		//printf("command: %s\n", cmd.c_str());

		// write to minisat input file
		minisat_input.open(preferences.minisat_input_file, std::ofstream::out | std::ofstream::trunc);
		minisat_input << formula_str;
		minisat_input.close();
		
		// run minisat and get it's command line output
		pipe = popen(cmd.c_str(), "r");
		if (!pipe) throw std::runtime_error("popen() failed!");
		try {
			while (fgets(buffer, sizeof buffer, pipe) != NULL) {
				minisat_cmd_response += buffer;
			}
		} catch (...) {
			pclose(pipe);
			throw;
		}
		pclose(pipe);
		//printf("minisat said: %s\n", minisat_cmd_response.c_str());
		
		// read minisat output file
		minisat_output.open(preferences.minisat_output_file, std::ofstream::in);

		streambuffer << minisat_output.rdbuf();

		return streambuffer.str();
}

bool check_minisat_result(std::string result)
{
	bool is_sat;

	// check if string says SAT or UNSAT
	//DEBUG("check was :%s\n", result.substr(0,5).c_str() );
	if(result.substr(0,3) == "SAT")
	{
		is_sat = true;
	}
	else if(result.substr(0,5) == "UNSAT")
	{
		is_sat = false;
	}else
	{
		fprintf(stderr, "minisat reply was bad");
		exit(EXIT_FAILURE);
	}


	return is_sat;
}

std::string get_minisat_proof_tree(std::string& minisat_cmd_response)
{
	unsigned proof_begin = minisat_cmd_response.find(BEGIN_MINISAT_PROOF_DELIMITER);
	unsigned end_pos_of_proof_begin = proof_begin + sizeof(BEGIN_MINISAT_PROOF_DELIMITER);
	unsigned proof_end = minisat_cmd_response.find(END_MINISAT_PROOF_DELIMITER);
	std::string proof_tree = minisat_cmd_response.substr (end_pos_of_proof_begin,proof_end-end_pos_of_proof_begin-1);
	//printf("%s\n", proof_tree.c_str());
	
	return proof_tree;
}

int split_string_at_line(int linenum, std::string str_in, std::string& str_1, std::string& str_2)
{
	std::size_t found = -1;
	for(int i=0; i<linenum; i++)
	{
		found = str_in.find("\n", found+1);
  		if (found == std::string::npos)
		{
			fprintf(stderr, "string was too big to find delimiter\n");
			printf("f: %s\n", str_in.c_str());
			exit(EXIT_FAILURE);
		}
	}
	str_1 = str_in.substr(0, found);
	str_2 = str_in.substr(found+1);

	return 0;
}

bool var_in_formula(std::string var, std::string f)
{
	// remove not if there is any
	if(var.at(0) == '-')
	{
		var = var.substr(1);
	}
	var.append(" ");
	f.insert(0,"\n");
	std::size_t var_linebreak = f.find(std::string(var).insert(0,"\n"));
	std::size_t var_space = f.find(std::string(var).insert(0," "));
	std::size_t var_negative = f.find(std::string(var).insert(0,"-"));


	if(var_negative != std::string::npos || var_space != std::string::npos || var_linebreak != std::string::npos )
	{
		return true;
	}else{
		return false;
	}
}

int append_if_in_formula(std::string var, std::string f, std::string& label)
{
	if (var_in_formula(var, f))
	{
		if(label == "")
		{
			label.append(var);
		}else{
			label.append(" " + var);
		}
	}
	return 0;
}

int add_clause_to_each_conjunct(std::string& conjuncts, std::string clause)
{
	std::size_t found = 0;
	std::size_t last_found = -1 - 1 * clause.length();
	while(true)
	{
		found = conjuncts.find("\n", last_found + clause.length() +1 );
		if (found == std::string::npos)
		{
			//std::string conjunct = conjuncts.substr(last_found );
			conjuncts.append(" " + clause);
			break;
		}
		//std::string conjunct(conjuncts.begin() + last_found, conjuncts.begin() + found);
		//printf( "%s, ", conjunct.c_str() );

		conjuncts.insert(found, " " + clause);
		
		last_found = found + 1;
	}

	return 0;
}

std::string disjunct_clauses(std::string left, std::string right)
{
	std::size_t found = 0;
	std::size_t last_found = 0;

	if(left == TRUE_STR || right == TRUE_STR)
	{
		return TRUE_STR;
	}
	if(left == FALSE_STR)
	{
		return right;
	}
	if(right == FALSE_STR)
	{
		return left;
	}

	
	while(true)
	{
		found = right.find("\n", last_found);
		if (found == std::string::npos)
		{
			std::string clause = right.substr(last_found );
			add_clause_to_each_conjunct(left, clause);
			break;
		}
		std::string clause(right.begin() + last_found, right.begin() + found);
		//printf( "%s, ", clause.c_str() );

		add_clause_to_each_conjunct(left, clause);

		last_found = found +1;
	}

	return left;
}


std::string conjunct_clauses(std::string left, std::string right)
{

	if(left == FALSE_STR || right == FALSE_STR)
	{
		return FALSE_STR;
	}
	if(left == TRUE_STR)
	{
		return right;
	}
	if(right == TRUE_STR)
	{
		return left;
	}

	return left.append("\n").append(right);

}

// labeling algorithm
// parse proof tree
// root is in f1 -> drop variables not in f2
// root is in f2 -> true
// chain If resolvent is in not in f2, p(c) = p(c1) or p(c2)
// else p(c) = p(c1) ^ p(c2).
std::vector<std::vector<literal>> calc_interpolant(std::string f1,std::string f2,std::string proof_tree)
{
	std::vector<std::vector<std::vector<literal>>> labels;


    std::istringstream stream(proof_tree);
    std::string line;

	std::size_t label_number;

    while (std::getline(stream, line)) {
		
		std::size_t semicolon_pos;
		std::size_t second_space_pos;
		std::string node;

		semicolon_pos = line.find(":");
  		if (semicolon_pos == std::string::npos)
		{
			fprintf(stderr, "did not find : in line of proof tree");
			exit(EXIT_FAILURE);
		}
		label_number = std::stoi(line.substr(0, semicolon_pos));


		second_space_pos = line.find(" ", semicolon_pos+2);
		if (second_space_pos == std::string::npos)
		{
			fprintf(stderr, "did not find second space in line of proof tree");
			exit(EXIT_FAILURE);
		}
		node = line.substr(second_space_pos+1);

		//printf("line: %s\n", line.c_str());
		DEBUG("node: %s\n", node.c_str());

		if (std::string(line.begin() + semicolon_pos + 2 , line.begin() + second_space_pos ) == "ROOT")
		{
			// root is in f1 -> drop variables not in f2
			if ( std::string(f1).insert(0,"\n").find(std::string(node).append(" 0").insert(0,"\n")) != std::string::npos) {
				// drop variables not in f2
				std::string label_str = "";
				std::vector<std::vector<literal>> label_internal;
				std::size_t found = 0;
				std::size_t last_found = 0;
				
				while(true)
				{
					found = node.find(" ", last_found);
					if (found == std::string::npos)
					{
						std::string var = node.substr(last_found );
						//printf( "%s\n", var.c_str() );
						append_if_in_formula(var, f2, label_str);
						break;
					}
					std::string var(node.begin() + last_found, node.begin() + found);
					//printf( "%s, ", var.c_str() );

					append_if_in_formula(var, f2, label_str);

					last_found = found +1;
				}
				if(labels.size() <= label_number) labels.resize(label_number);
				// if all variables were dropped, set the label to false
				if(label_str == "")
				{
					label_str = FALSE_STR;
				}
				//printf("label: %s\n", label.c_str());
				formula_str_to_struct(label_str, label_internal);
				labels.insert(labels.begin() + label_number, label_internal);
				//std::cout << "found!" << '\n';
			// root is in f2 -> true
			}else{ //if(std::string(f2).insert(0,"\n").find(std::string(node).append(" 0").insert(0,"\n")) != std::string::npos) {
				// add true to formula
				std::vector<std::vector<literal>> label_internal;
				if(labels.size() <= label_number) labels.resize(label_number);
				formula_str_to_struct(TRUE_STR, label_internal);
				labels.insert(labels.begin() + label_number, label_internal);
				// TODO uncomment continue
				//continue;
			}/*else{
				fprintf(stderr, "did not find node of proof tree in formula\n");
				fprintf(stderr, "%s\n", std::string(node).append(" 0").insert(0,"\n").c_str() );
				exit(EXIT_FAILURE);
			}*/
			

		} else if(std::string(line.begin() + semicolon_pos + 2 , line.begin() + second_space_pos ) == "CHAIN")
		{
			std::vector<std::vector<literal>> label_internal;
			std::size_t found = 0;
			std::size_t last_found = 0;
			std::vector<std::vector<literal>> left_label;
			std::vector<std::vector<literal>> right_label;
			//std::string resolvent_var;
			int left_label_index;
			int right_label_index;

			// find first left label
			found = node.find(" ", 0);
			if (found == std::string::npos)
			{
				fprintf(stderr, "did not find first space in a CHAIN node of proof tree\n");
				exit(EXIT_FAILURE);
			}
			left_label_index = std::stoi(std::string (node.begin(), node.begin() + found));
			left_label = labels[left_label_index];
			last_found = found + 1;
			//DEBUG("left label: %s\n", left_label.c_str());
			//int cnt = 0;
			while(true)
			{
				//printf("cnt: %d\n", cnt++);
				if(node.at(found+1) == '=')
				{
					break;
				}
				found = node.find(" ", last_found);
				if (found == std::string::npos)
				{
					fprintf(stderr, "did not find correct character in a CHAIN node of proof tree\n");
					exit(EXIT_FAILURE);
				}
				std::string resolvent_var(node.begin() + last_found + 1, node.begin() + found - 1);
				DEBUG( "resolvent var: %s\n", resolvent_var.c_str() );
				last_found = found +1;

				found = node.find(" ", last_found);
				if (found == std::string::npos)
				{
					fprintf(stderr, "did not find correct character in a CHAIN node of proof tree\n");
					exit(EXIT_FAILURE);
				}
				right_label_index = std::stoi(std::string(node.begin() + last_found, node.begin() + found));
				right_label = labels[right_label_index];
				//DEBUG( "right label: %s\n", right_label.c_str() );
				last_found = found +1;

				//printf("left_label: "); print_internal(left_label);
				//printf("right_label: "); print_internal(right_label);

				// do something with left and right label & resolvant
				//if(cnt >=123) exit(EXIT_FAILURE);
				
				if(!var_in_formula(resolvent_var, f2))
				{
					// chain If resolvent is in not in f2, p(c) = p(c1) or p(c2)
					left_label = disjunct_internal(left_label, right_label, true);
					//DEBUG("disjunct res: %s\n", left_label.c_str());
					//printf("disjunct_internal: "); print_internal(left_label);
					
				}else{
					// else p(c) = p(c1) ^ p(c2).
					left_label = conjunct_internal(left_label, right_label);
					//DEBUG("conjunct res: %s\n", left_label.c_str());
					//printf("conjunct_internal: "); print_internal(left_label);
				}

			}
			if(labels.size() <= label_number) labels.resize(label_number);
			labels.insert(labels.begin() + label_number, left_label);

			//printf("node in CHAIN: %s\n", node.c_str());
		}else{
			fprintf(stderr, "wrong proof tree node received");
			exit(EXIT_FAILURE);
		}
    }
	//printf("tree: \n %s\n", proof_tree.c_str());
	/*for(auto& label : labels)
	{
		print_internal(label);
	}*/
	
	return labels[label_number];
}

int formula_str_to_struct(std::string str, std::vector<std::vector<literal>>& internal)
{
	std::string label = "";
	std::size_t found = 0;
	std::size_t last_found = 0;
	int current_clause_index = 0;
	std::vector<literal> current_clause;
	
	
	str = std::regex_replace( str, std::regex(" \n"), "\n" );
	str = std::regex_replace( str, std::regex("\n"), " \n" );
	
	while(true)
	{
		struct literal current_literal;
		std::string var;
		bool last = false;
		bool add_to_clause = true;

		found = str.find(" ", last_found);
		if (found == std::string::npos)
		{
			var = str.substr(last_found );
			//printf( "%s\n", var.c_str() );
			last = true;
		}else
		{
			std::string temp(str.begin() + last_found, str.begin() + found);
			var = temp;
		}
		
		//printf( "%s, ", var.c_str() );

		if(var.at(0) == '\n')
		{
			var = var.substr(1);
			internal.push_back(current_clause);
			current_clause_index++;
			current_clause.clear();
		}
		
		
		if(var.at(0) == '-')
		{
			var = var.substr(1);
			current_literal.neg = true;
		}else{
			current_literal.neg = false;
		}
		
		current_literal.l = std::stoi(var);

		/*if(str == TRUE_STR)
		{
			current_literal.is_true = true;
		}else if(str == FALSE_STR)
		{
			current_literal.is_false = true;
		}*/


		//printf("var: %s\n", var.c_str());
		//current_literal.neg ? printf( "-%d, ", current_literal.l ) : printf( "%d, ", current_literal.l );
		for (auto &lit_in_clause : current_clause)
		{  
			if(current_literal.l == lit_in_clause.l && current_literal.neg == lit_in_clause.neg)
			{
				add_to_clause = false;
			}
		}
		if(add_to_clause)
		{
			current_clause.push_back(current_literal);
		}
		

		if(last)
		{
			internal.push_back(current_clause);
			break;
		}
		

		last_found = found +1;
	}
	
	return 0;
}

void print_internal(std::vector<std::vector<literal>>& internal)
{
	printf("internal: ");
	for (auto &current_clause : internal)
	{  
		for (auto &current_literal : current_clause)
		{  
			current_literal.neg ? printf( "-%d ", current_literal.l ) : printf( "%d ", current_literal.l );
		}
		printf("\n");
	}
}

std::string internal_to_dimacs(std::vector<std::vector<literal>>& internal)
{
	std::string dimacs = "";
	for (auto &current_clause : internal)
	{
		std::sort (current_clause.begin(), current_clause.end(), internal_clause_comperator);
		for (auto &current_literal : current_clause)
		{
			current_literal.neg ? dimacs.append( "-" + std::to_string(current_literal.l) + " " ) : dimacs.append( std::to_string(current_literal.l) + " " );
		}
		dimacs.pop_back();
		dimacs.append(" 0\n");
	}
	//dimacs.pop_back();
	return dimacs;
}

int state_substitution(int max_var_index, std::vector<std::vector<literal>>& internal)
{
	for (auto &current_clause : internal)
	{  
		for (auto &current_literal : current_clause)
		{  
			if(current_literal.l > max_var_index)
			{
				current_literal.l = current_literal.l - max_var_index;
			}
		}
	}
	return 0;
}

bool clause_in_internal(std::vector<std::vector<literal>>& internal, std::vector<literal> clause )
{
	bool in_internal = false;
	//std::sort (internal.begin(), internal.end(), internal_comperator);
	//std::sort (clause.begin(), clause.end(), internal_clause_comperator);
	for (auto& current_clause : internal)
	{
		if(current_clause.size() > clause.size())
		{
			continue;
		}

		//std::sort (current_clause.begin(), current_clause.end(), internal_clause_comperator);

		bool literals_equal = true;
		for(std::vector<literal>::size_type k = 0; k < current_clause.size(); k++)
		{
			std::vector<literal>::iterator it = std::find(clause.begin(), clause.end(), current_clause[k]);
			if(it == clause.end())
			{
				literals_equal = false;
				break;
			}
		}

		//if(std::equal(current_clause.begin(), current_clause.end(), clause.begin() ))
		if(literals_equal)
		{
			in_internal = true;
			break;
		}
	}
	/*std::sort (clause.begin(), clause.end(), internal_clause_comperator);
	for(std::vector<std::vector<literal>>::size_type i = 0; i < internal.size(); i++)
	{
		bool is_equal_up_to_i_size = true;
		std::sort (internal[i].begin(), internal[i].end(), internal_clause_comperator);
		if(internal[i].size() <= clause.size())
		{
			for(std::vector<literal>::size_type k = 0; k < internal[i].size(); k++)
			{
				if(internal[i][k] != clause[k])
				{
					is_equal_up_to_i_size = false;
					break;
				}
			}
		}else{
			for(std::vector<literal>::size_type k = 0; k < clause.size(); k++)
			{
				if(internal[i][k] != clause[k])
				{
					is_equal_up_to_i_size = false;
					break;
				}
			}
		}
		if(is_equal_up_to_i_size)
		{
			return true;
		}
	}*/
	return in_internal;
}

std::vector<std::vector<literal>> cleanup_internal(std::vector<std::vector<literal>> internal)
{
	std::vector<std::vector<literal>> cleaned_internal;
	std::vector<int> remove;
	// sort by size, smallest first
	std::sort (internal.begin(), internal.end(), internal_comperator);
	// sort clauses, smallest literal first
	/*for (auto &current_clause : internal)
	{
		std::sort (current_clause.begin(), current_clause.end(), internal_clause_comperator);
	}*/

	//printf("interpolant before: "); print_internal(internal);


	for(std::vector<std::vector<literal>>::size_type i = 0; i < internal.size(); i++)
	{
		if(std::find(remove.begin(), remove.end(), i) != remove.end())
		{
			continue;
		}else{
			cleaned_internal.push_back(internal[i]);
		}
		for(std::vector<std::vector<literal>>::size_type j = i+1; j < internal.size(); j++)
		{

			bool literals_equal = true;
			for(std::vector<literal>::size_type k = 0; k < internal[i].size(); k++)
			{
				std::vector<literal>::iterator it = std::find(internal[j].begin(), internal[j].end(), internal[i][k]);
				if(it == internal[j].end())
				{
					literals_equal = false;
					break;
				}
			}
			/*bool is_equal_up_to_i_size = true;
			//TODO check up to interal[i] literals
			for(std::vector<literal>::size_type k = 0; k < internal[i].size(); k++)
			{
				if(internal[i][k] != internal[j][k])
				{
					is_equal_up_to_i_size = false;
					break;
				}
			}*/
			if(literals_equal)
			{
				//add indedx to remove
				remove.push_back(j);
			}
		}
	}
	//printf("interpolant after: "); print_internal(cleaned_internal);

	return cleaned_internal;
}

std::vector<std::vector<literal>> disjunct_internal(std::vector<std::vector<literal>> left, std::vector<std::vector<literal>> right, bool remove_duplicates)
{
	std::vector<std::vector<literal>> return_internal;
	std::vector<std::vector<literal>> true_internal;
	std::vector<std::vector<literal>> false_internal;
	formula_str_to_struct(TRUE_STR, true_internal);
	formula_str_to_struct(FALSE_STR, false_internal);

	if(left == true_internal || right == true_internal)
	{
		return true_internal;
	}else if(left == false_internal)
	{
		return right;
	}else if(right == false_internal)
	{
		return left;
	}else if(left == right)
	{
		return left;
	}

	
	for (auto &current_clause_left : left)
	{
		//std::sort (current_clause_left.begin(), current_clause_left.end(), internal_clause_comperator);
		for (auto &current_clause_right : right)
		{
			bool skip_clause = false;
			std::vector<literal> copy_clause_left(current_clause_left);
			//std::sort (current_clause_right.begin(), current_clause_right.end(), internal_clause_comperator);
			
			if(current_clause_left == current_clause_right && !clause_in_internal(return_internal, copy_clause_left))
			{
				return_internal.push_back(copy_clause_left);
				continue;
			}
			

			for (auto &current_literal_right : current_clause_right)
			{  
				bool not_already_in_clause = true;
				for (auto &current_literal_left : copy_clause_left)
				{
					if(current_literal_left.l == current_literal_right.l && current_literal_left.neg == current_literal_right.neg)
					{
						not_already_in_clause = false;
					}
					if(current_literal_left.l == current_literal_right.l && current_literal_left.neg != current_literal_right.neg)
					{
						skip_clause = true;
						break;
					}
				}
				if(skip_clause)
				{
					break;
				}
				if(not_already_in_clause)
				{
					for(std::vector<literal>::size_type k = 0; k <= copy_clause_left.size(); k++)
					{
						if(k == copy_clause_left.size())
						{
							copy_clause_left.push_back(current_literal_right);
							break;
						}else if(current_literal_right.l < copy_clause_left[k].l)
						{
							copy_clause_left.insert(copy_clause_left.begin() + k, current_literal_right);
							break;
						}
					}
					
				}
				
			}
			if(!skip_clause && (!remove_duplicates || !clause_in_internal(return_internal, copy_clause_left) ))
			{
				return_internal.push_back(copy_clause_left);
			}
			
		}
	}
	// remove all true clauses
	if(return_internal.empty())
	{
		return_internal = true_internal;
	}

	return (return_internal);
}

std::vector<std::vector<literal>> conjunct_internal(std::vector<std::vector<literal>> left, std::vector<std::vector<literal>> right)
{
	std::vector<std::vector<literal>> return_internal(left);
	std::vector<std::vector<literal>> true_internal;
	std::vector<std::vector<literal>> false_internal;
	formula_str_to_struct(TRUE_STR, true_internal);
	formula_str_to_struct(FALSE_STR, false_internal);
	

	if(left == false_internal || right == false_internal)
	{
		return false_internal;
	}else if(left == true_internal)
	{
		return right;
	}else if(right == true_internal)
	{
		return left;
	}else if(left == right)
	{
		return left;
	}

	for (auto &current_clause_right : right)
	{
		/*bool not_already_in_left = true;
		for (auto &current_clause_left : left)
		{
			std::sort (current_clause_right.begin(), current_clause_right.end(), internal_clause_comperator);
			std::sort (current_clause_left.begin(), current_clause_left.end(), internal_clause_comperator);

			if(std::equal(current_clause_left.begin(), current_clause_left.end(), current_clause_right.begin() ))
			{
				not_already_in_left = false;
			}
		}*/
		if(!clause_in_internal(return_internal, current_clause_right)) 
		{
			return_internal.push_back(current_clause_right);
		}
	}
	return return_internal;
}

std::vector<std::vector<literal>> negate_internal(std::vector<std::vector<literal>> internal)
{
	std::vector<std::vector<literal>> negated_internal;
	int largest_literal = 0;
	int new_literal_index;
	std::vector<int> or_literals;
	// negate every literal
	for (auto &current_clause : internal)
	{  
		for (auto &current_literal : current_clause)
		{
			current_literal.neg = !current_literal.neg;
			if(current_literal.l > largest_literal)
			{
				largest_literal = current_literal.l;
			}
		}
	}
	// formula is now in dnf, i.e. and and or clauses are swapped
	// therefore convert to cnf
	// Tseytin Transformation
	new_literal_index = largest_literal+1;
	for (auto &current_clause : internal)
	{  
		// equivalence for single literal
		for(std::vector<literal>::size_type i = 0; i < current_clause.size(); i++)
		{
			std::vector<literal> new_clause;
			struct literal current_literal = current_clause[i];
			//struct literal new_literal = current_clause[i];
			
			//add new_literal <-> old_literal
			new_clause.push_back(make_literal(new_literal_index, true));
			new_clause.push_back(make_literal(current_literal.l, current_literal.neg));
			negated_internal.push_back(new_clause);
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, false));
			new_clause.push_back(make_literal(current_literal.l, !current_literal.neg));
			negated_internal.push_back(new_clause);

			//add and clauses
			// 3 <-> 2 and 1
			if(i >= 1)
			{
				new_literal_index++;
				new_clause.clear();
				new_clause.push_back(make_literal(new_literal_index, true));
				new_clause.push_back(make_literal(new_literal_index-1, false));
				negated_internal.push_back(new_clause);
				new_clause.clear();
				new_clause.push_back(make_literal(new_literal_index, true));
				new_clause.push_back(make_literal(new_literal_index-2, false));
				negated_internal.push_back(new_clause);
				new_clause.clear();
				new_clause.push_back(make_literal(new_literal_index, false));
				new_clause.push_back(make_literal(new_literal_index-1, true));
				new_clause.push_back(make_literal(new_literal_index-2, true));
				negated_internal.push_back(new_clause);
			}

			// if last literal in clause
			if(i == current_clause.size()-1)
			{
				or_literals.push_back(new_literal_index);
			}
			new_literal_index++;
		}
	}
	// add or clauses
	// 3 <-> 2 or 1
	for(std::vector<literal>::size_type i = 0; i < or_literals.size(); i++)
	{
		std::vector<literal> new_clause;
		if(i==0)
		{
			continue;
		}else if(i==1)
		{
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, false));
			new_clause.push_back(make_literal(or_literals[0], true));
			negated_internal.push_back(new_clause);
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, false));
			new_clause.push_back(make_literal(or_literals[1], true));
			negated_internal.push_back(new_clause);
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, true));
			new_clause.push_back(make_literal(or_literals[0], false));
			new_clause.push_back(make_literal(or_literals[1], false));
			negated_internal.push_back(new_clause);
		}else
		{
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, false));
			new_clause.push_back(make_literal(new_literal_index-1, true));
			negated_internal.push_back(new_clause);
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, false));
			new_clause.push_back(make_literal(or_literals[i], true));
			negated_internal.push_back(new_clause);
			new_clause.clear();
			new_clause.push_back(make_literal(new_literal_index, true));
			new_clause.push_back(make_literal(new_literal_index-1, false));
			new_clause.push_back(make_literal(or_literals[i], false));
			negated_internal.push_back(new_clause);
		}
		new_literal_index++;
	}
	std::vector<literal> new_clause;
	new_clause.push_back(make_literal(new_literal_index-1, false));
	negated_internal.push_back(new_clause);

	return negated_internal;
}


int main( int argc, char* argv[] )
{
	int current_k = 0;

	int max_var_index;
	std::vector<int> inputs;
	std::vector<latch> latches;
	int output;
	std::vector<and_gate> and_gates;

	std::string minisat_result;
	std::string minisat_cmd_response;

	std::string formula_str;
	std::string init_formula_str;
	std::string transition_formula_str;
	//std::string and_formula_str;
	//std::string latch_formula_str;

	//part 2
	std::string proof_tree;
	std::string f1;
	std::string f2;
	std::vector<int> clauses_by_k;
	int init_clauses = 0;
	int and_clauses = 0;
	int latch_clauses = 0;
	int transition_clauses = 0;
	//int interpolant_k;
	std::string interpolant_str;

	std::chrono::time_point<std::chrono::high_resolution_clock> starttime, endtime;
	starttime = std::chrono::high_resolution_clock::now(); 
    parse_args(argc, argv);

	max_var_index = parse_aiger(preferences.input_file, inputs, latches, output, and_gates);

	// check if output is constant
	if(output == 1)
	{
		found_solution(false);
	}else if(output == 0)
	{
		found_solution(true);
	}

	if(preferences.interpolant)
	{
		// check with interpolat calculation
		preferences.k = 3;//latches.size();	// set k to the maximum diameter 
	}
	// check up to k steps
	init_clauses = init_formula(init_formula_str, inputs, latches);
	and_clauses = and_gates_formula(init_formula_str, max_var_index, 0, and_gates);
	init_clauses = init_clauses + and_clauses;

	current_k = 0;
	while (current_k <= preferences.k)
	{
		//int current_variables = (max_var_index) * (current_k+1);
		bool is_sat;

		// clear previous formula
		formula_str.clear();

		formula_str.append(init_formula_str);

		// append and gates for each k iteration
		if(current_k > 0)
		{
			and_clauses = and_gates_formula(transition_formula_str, max_var_index, current_k, and_gates);
			transition_clauses = transition_clauses + and_clauses;
		}
		
		//formula_str.append(and_formula_str);

		// append latches for each k iteration
		// equals the transition
		latch_clauses = latch_formula(transition_formula_str, max_var_index, current_k, latches);
		transition_clauses = transition_clauses + latch_clauses;
		//formula_str.append(latch_formula_str);
		formula_str.append(transition_formula_str);

		safety_property_formula( formula_str, max_var_index,  current_k,  output);

		DEBUG("checking at k=%d\n", current_k);
		//DEBUG("formula with %d variables at k=%d:\n%s", current_variables, current_k, formula_str.c_str());
		
		minisat_result = get_minisat(formula_str,minisat_cmd_response);
		is_sat = check_minisat_result(minisat_result);

		DEBUG("minisat result: %s", minisat_result.c_str());

		if(is_sat)
		{
			found_solution(false);
		}
		clauses_by_k.push_back(init_clauses + transition_clauses);
		//printf("clauses at k=%d is %d\n", current_k, clauses_by_k[current_k]);


		if(preferences.interpolant)
		{
			if(current_k < preferences.k)
			{
				current_k ++;
				continue;
			}
			std::string r_str = init_formula_str;
			std::vector<std::vector<literal>> r_internal;
			std::vector<std::vector<literal>> interpolant_internal;
			int current_one_step_clauses = clauses_by_k[1];
			r_str = std::regex_replace( r_str, std::regex(" 0"), "" );
			r_str.erase (r_str.end()-1, r_str.end());		//remove last \n
			//boost::replace_all(R, " 0\n", "\n");
			formula_str_to_struct(r_str, r_internal);
			

			proof_tree = get_minisat_proof_tree(minisat_cmd_response);

			//interpolant_k = 1;
			//while(interpolant_k < preferences.k)
			while(true)
			{
				printf("clauses: %d\n", current_one_step_clauses);
				split_string_at_line(current_one_step_clauses, formula_str, f1, f2);
				//printf("f1: %s\n\n", f1.c_str());
				//printf("f2: %s\n", f2.c_str());
				
				interpolant_internal = calc_interpolant(f1, f2, proof_tree);
				//printf("interpolant: %s\n", interpolant_str.c_str());
				//printf("R: %s\n", r_str.c_str());

				
				//formula_str_to_struct(interpolant_str, interpolant_internal);

				
				// R' = interpolant, with var substitution from one state to zero state variables
				state_substitution(max_var_index, interpolant_internal);
				interpolant_internal = cleanup_internal(interpolant_internal);
				//print_internal(interpolant_internal);
				
				
				
				// if new_interpolant(R') => R 
				// aka (R' ∧ ¬R ) is UNSAT
				std::string void_cmd_response;
				std::vector<std::vector<literal>> convergence_check_internal(r_internal);
				//TODO DO THIS function
				convergence_check_internal = negate_internal(convergence_check_internal);
				convergence_check_internal = conjunct_internal(convergence_check_internal, interpolant_internal);
				//printf("interpolant: "); print_internal(interpolant_internal);
				//printf("r: "); print_internal(r_internal);
				//printf("r clauses: %d, init: %d, step1: %d\n", r_internal.size(), clauses_by_k[0], clauses_by_k[1]);
				//printf("convergence_check: "); print_internal(convergence_check_internal);
				//exit(-1);

				minisat_result = get_minisat(internal_to_dimacs(convergence_check_internal),void_cmd_response);
				is_sat = check_minisat_result(minisat_result);
				if(!is_sat)
				{
					//TODO change
					//return 0;
					found_solution(true);
				}
				

				// R = R v R'
				//printf("disjunct begin\n");
				r_internal = disjunct_internal(r_internal, interpolant_internal, true);
				r_internal = cleanup_internal(r_internal);
				//printf("disjunct end\n");

				//printf("dimacs: %s\n", internal_to_dimacs(r_internal).c_str());
				//r_str = disjunct_clauses(r_str, interpolant_str);
				// if R ^ T ^ F == SAT  =>  break; i.e. k++
				formula_str.clear();
				formula_str.append(internal_to_dimacs(r_internal));
				formula_str.append(transition_formula_str);
				safety_property_formula( formula_str, max_var_index,  current_k,  output);
				minisat_result = get_minisat(formula_str,minisat_cmd_response);
				is_sat = check_minisat_result(minisat_result);
				if(is_sat)
				{
					break;
				}
				current_one_step_clauses = clauses_by_k[1] - clauses_by_k[0] + r_internal.size();
				proof_tree = get_minisat_proof_tree(minisat_cmd_response);

				//interpolant_k++;
			}
			
			//exit(EXIT_FAILURE);
			
			preferences.k = preferences.k + 1;
			printf("k: %d\n\n",  current_k);
			printf("init c: %d\n", init_clauses);
		}


		current_k ++;
	}
	

	

	//std::system( ("echo " + formula_str + " | ./minisat/minisat -r" + std::string(preferences.minisat_output_file)).c_str() );

	endtime = std::chrono::high_resolution_clock::now(); 
    

	//printf("output: %d\n", output);

	auto duration = std::chrono::duration_cast<std::chrono::seconds>(endtime - starttime); 
    DEBUG("BMC took %li seconds\n", duration.count());

	found_solution(true);

}