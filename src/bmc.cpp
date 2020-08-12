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
	// initialise latches to zero
	// latch Q is always even
	// -Q
	for(auto const& current_latch: latches) {
		if(current_latch.q != 0)
		{
			formula.append(not_str(std::to_string(current_latch.q/2)) + " 0\n");
		}
	}
	return 0;
}

int safety_property_formula(std::string& formula, int max_var_index, int k, int output)
{
	//e0 v e1 v e2 v...v ek
	for (int i=0; i <= k; i++)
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
			continue;
		}
		// I1 and I2 are true
		// O
		else if((current_and_gate.i1 == 1 && current_and_gate.i2 == 1) || (current_and_gate.o == 1))
		{
			formula.append(o + " 0\n" );
			continue;
		}
		// I1 is true
		// (¬I2 ∨ O) ∧ (¬O ∨ I2) 		
		else if(current_and_gate.i1 == 1)
		{
			formula.append(not_str(i2) + " " + o + " 0\n" );
			formula.append(not_str(o) + " " + i2 + " 0\n" );
			continue;
		}
		// I2 is true
		// (¬I1 ∨ O) ∧ (¬O ∨ I1) 
		else if(current_and_gate.i2 == 1)
		{
			formula.append(not_str(i1) + " " + o + " 0\n" );
			formula.append(not_str(o) + " " + i1 + " 0\n" );
			continue;
		}
		// simple and gate
		// O ↔ (I1 ∧ I2)
		// (¬I1 ∨ ¬I2 ∨ O) ∧ (¬O ∨ I1) ∧ (¬O ∨ I2) 
		else
		{
			formula.append(not_str(i1) + " " + not_str(i2) + " " + o + " 0\n" );
			formula.append(not_str(o) + " " + i1 + " 0\n" );
			formula.append(not_str(o) + " " + i2 + " 0\n" );
		}
	}
	return 0;
}

int latch_formula(std::string& formula, int max_var_index, int current_k, std::vector<latch> latches)
{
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
			continue;
		}
		// Q' true
		// Q
		else if(current_latch.q_prime == 1 )
		{
			formula.append(q + " 0\n" );
			continue;
		}
		// Q ↔ Q'
		// (¬Q' ∨ Q) ∧ (¬Q ∨ Q')
		else
		{
			formula.append(not_str(q_prime) + " " + q + " 0\n" );
			formula.append(not_str(q) + " " + q_prime + " 0\n" );
		}
	}
	return 0;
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

int parse_minisat_proof_tree(std::string& minisat_cmd_response)
{
	unsigned proof_begin = minisat_cmd_response.find(BEGIN_MINISAT_PROOF_DELIMITER);
	unsigned end_pos_of_proof_begin = proof_begin + sizeof(BEGIN_MINISAT_PROOF_DELIMITER);
	unsigned proof_end = minisat_cmd_response.find(END_MINISAT_PROOF_DELIMITER);
	std::string proof_tree = minisat_cmd_response.substr (end_pos_of_proof_begin,proof_end-end_pos_of_proof_begin-1);
	printf("%s\n", proof_tree.c_str());

	
	return 0;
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
	std::string and_formula_str;
	std::string latch_formula_str;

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
		preferences.k = 1;//latches.size();	// set k to the maximum diameter 
	}
	// check up to k steps
	init_formula(init_formula_str, inputs, latches);

	current_k = 0;
	while (current_k <= preferences.k)
	{
		int current_variables = (max_var_index) * (current_k+1);
		bool is_sat;

		// clear previous formula
		formula_str.clear();

		formula_str.append(init_formula_str);

		// append and gates for each k iteration
		and_gates_formula(and_formula_str, max_var_index, current_k, and_gates);
		formula_str.append(and_formula_str);

		// append latches for each k iteration
		// equals the transition
		latch_formula(latch_formula_str, max_var_index, current_k, latches);
		formula_str.append(latch_formula_str);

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

		if(preferences.interpolant)
		{
			if(current_k <= 0)
			{
				current_k ++;
				continue;
			}

			parse_minisat_proof_tree(minisat_cmd_response);
			//exit(EXIT_FAILURE);
			
			preferences.k = preferences.k + 1;
			printf("k: %d\n\n",  preferences.k);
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