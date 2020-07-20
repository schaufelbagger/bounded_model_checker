#include <bmc.h>

//=== Global Variables ===
static const char* progname = "bmc"; /* default name */

static struct settings preferences;

//char const *log_format = "%s;%s;%d;%d;%.20Lf;%.20Lf;%.20Lf\n";

const char  * short_opt = "hk:pi:o:";

static struct option long_opt[] =
	{
		{"help", no_argument,       NULL, 'h'},
		{"steps", optional_argument, NULL, 'k'},
		{"interpolant", no_argument , NULL, 'p'},
		{"input-file", required_argument , NULL, 'i'},
		{"output-file", optional_argument , NULL, 'o'},
		{NULL, 0,  NULL, 0  }
	};

//=== Funktions ===


static void usage()
{
	fprintf(stderr,"USAGE: %s -k <number of steps> [-i <input-file>] [-o output-file] \n",progname);
	fprintf(stderr,"Parameters:\n");
	printf("--steps \t\t-k \t Number of steps\n");
	printf("--interpolant \t\t-p \t if the interpolant should be calculated\n");
	printf("--input-file \t\t-i \t file to be checked\n");
	printf("--output-file \t\t-o \t file where the loggings shall be stored\n");

	exit(EXIT_FAILURE);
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
            case 'o':
				preferences.output_file = optarg;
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

int parse_aiger(char* input_file, std::vector<int> &inputs, std::vector<latch> &latches, int &output, std::vector<and_gate> &and_gates)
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
	printf("m: %d, i: %d, l: %d, o: %d, a: %d\n" ,m,i,l,o,a);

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

int main( int argc, char* argv[] )
{
	int i=0;

	int max_var_index;
	std::vector<int> inputs;
	std::vector<latch> latches;
	int output;
	std::vector<and_gate> and_gates;

	std::chrono::time_point<std::chrono::high_resolution_clock> starttime, endtime;
	starttime = std::chrono::high_resolution_clock::now(); 
    parse_args(argc, argv);

	max_var_index = parse_aiger(preferences.input_file, inputs, latches, output, and_gates);

	

	endtime = std::chrono::high_resolution_clock::now(); 
    

	printf("output: %d\n", output);

	auto duration = std::chrono::duration_cast<std::chrono::seconds>(endtime - starttime); 
    printf("BMC took %li seconds\n", duration.count());


}