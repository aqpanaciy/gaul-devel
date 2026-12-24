/**********************************************************************
  gaul.h
 **********************************************************************

  gaul - Genetic Algorithm Utility Library.
  Copyright ©2000-2009, Stewart Adcock (http://saa.dyndns.org/)
  All rights reserved.

  The latest version of this program should be available at:
  http://gaul.sourceforge.net/

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.  Alternatively, if your project
  is incompatible with the GPL, I will probably agree to requests
  for permission to use the terms of any other license.

  This program is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY WHATSOEVER.

  A full copy of the GNU General Public License should be in the file
  "COPYING" provided with this distribution; if not, see:
  http://www.gnu.org/

 **********************************************************************

  Synopsis:	Public header file for GAUL.

		This file should be included by any code that will
		be linking to libgaul.

 **********************************************************************/

#ifndef GAUL_H_INCLUDED
#define GAUL_H_INCLUDED

/**********************************************************************
 * Include requisite headers.
 **********************************************************************/

#include "gaul/gaul_util.h"	/* General header containing commonly
				   used convenience definitions.
				   This also includes a platform-
				   specific configuration file. */

/*
 * Portable programming utilities.
 */
#include "gaul/compatibility.h"      /* For portability stuff. */
#include "gaul/linkedlist.h"         /* For linked lists. */
#include "gaul/log_util.h"           /* For logging facilities. */
#include "gaul/memory_util.h"        /* Memory handling. */
#include "gaul/random_util.h"        /* For PRNGs. */
#include "gaul/mt19937.h"
#include "gaul/table_util.h"         /* Handling unique integer ids. */
#include "gaul/avltree.h"
#include "gaul/memory_chunks.h"
#include "gaul/nn_util.h"
#include "gaul/timer_util.h"

#ifdef HAVE_LIMITS_H
#include <limits.h>
#endif
#include <math.h>
#include <sys/types.h>
#ifdef HAVE_SYS_WAIT_H
#include <sys/wait.h>
#endif
#ifdef HAVE_SLANG
#include <slang.h>
#endif

GAUL_BEGIN_DECLS

/**********************************************************************
 * Forward declarations.
 * The public layouts follow the callback types below.
 **********************************************************************/

/* The entity datatype stores single individuals. */
typedef struct entity_t entity;
/* The population datatype stores single populations. */
typedef struct population_t population;

/**********************************************************************
 * Enumerated types, used to define varients of the GA algorithms.
 **********************************************************************/

/*
 * Evolutionary mode.
 */
typedef enum ga_scheme_type_t
  {
  GA_SCHEME_DARWIN = 0,
  GA_SCHEME_LAMARCK_PARENTS = 1,
  GA_SCHEME_LAMARCK_CHILDREN = 2,
  GA_SCHEME_LAMARCK_ALL = 3,
  GA_SCHEME_BALDWIN_PARENTS = 4,
  GA_SCHEME_BALDWIN_CHILDREN = 8,
  GA_SCHEME_BALDWIN_ALL = 12
  } ga_scheme_type;

/*
 * Elitism mode.
 */
typedef enum ga_elitism_type_t
  {
  GA_ELITISM_UNKNOWN = 0,
  GA_ELITISM_NULL = 0,
  GA_ELITISM_PARENTS_SURVIVE = 1,
  GA_ELITISM_ONE_PARENT_SURVIVES = 2,
  GA_ELITISM_PARENTS_DIE = 3,
  GA_ELITISM_RESCORE_PARENTS = 4,
  GA_ELITISM_BEST_SET_SURVIVE = 5,
  GA_ELITISM_PARETO_SET_SURVIVE = 6
  } ga_elitism_type;

/*
 * Stategies available with Differential Evolution implementation.
 */
typedef enum de_strategy_t
  {
  GA_DE_STRATEGY_UNKNOWN = 0,
  GA_DE_STRATEGY_BEST = 1,
  GA_DE_STRATEGY_RAND = 2,
  GA_DE_STRATEGY_RANDTOBEST = 3
  } ga_de_strategy_type;

typedef enum de_crossover_t
  {
  GA_DE_CROSSOVER_UNKNOWN = 0,
  GA_DE_CROSSOVER_BINOMIAL = 1,
  GA_DE_CROSSOVER_EXPONENTIAL = 2
  } ga_de_crossover_type;

/**********************************************************************
 * Callback function typedefs.
 **********************************************************************/
/*
 * Analysis and termination.
 */
/* GAgeneration_hook is called at the beginning of each generation by
 * all evolutionary functions. */
typedef boolean (*GAgeneration_hook)(const int generation, population *pop);
/* GAiteration_hook is called at the beginning of each iteration by
 * all non-evolutionary functions. */
typedef boolean (*GAiteration_hook)(const int iteration, entity *entity);

/*
 * Phenome (A general purpose per-entity and per-population data cache) handling.
 */
/* GAdata_destructor is used to deallocate phenomic data. */
/* GAdata_destructor is also used to deallocate population-wide data. */
typedef void    (*GAdata_destructor)(vpointer data);
/* GAdata_ref_incrementor is used for reference counting of phenomic data. */
typedef void    (*GAdata_ref_incrementor)(vpointer data);
/* GAdata_copy is used for copying of population-wide data. */
typedef vpointer (*GAdata_copy)(vpointer data);

/*
 * Genome handling.
 */
/* GAchromosome_constructor is used to allocate single chromosomes. */
typedef boolean (*GAchromosome_constructor)(population *pop, entity *entity);
/* GAchromosome_destructor is used to deallocate single chromosomes. */
typedef void    (*GAchromosome_destructor)(population *pop, entity *entity);
/* GAchromosome_replicate is used to clone single chromosomes. */
typedef void    (*GAchromosome_replicate)(const population *pop, entity *parent, entity *child, const int chromosomeid);
/* GAchromosome_to_bytes is used to pack genomic data into a
 * contiguous block of memory. */
typedef unsigned int    (*GAchromosome_to_bytes)(const population *pop, entity *joe, gaulbyte **bytes, unsigned int *max_bytes);
/* GAchromosome_from_bytes is used to unpack genomic data from a
 * contiguous block of memory. */
typedef void    (*GAchromosome_from_bytes)(const population *pop, entity *joe, gaulbyte *bytes);
/* GAchromosome_to_string is used to generate a human readable
 * representation of genomic data. */
typedef char    *(*GAchromosome_to_string)(const population *pop, const entity *joe, char *text, size_t *textlen);

/*
 * GA operations.
 *
 * FIXME: Adaptation prototype should match the mutation prototype so that
 * the adaptation local optimisation algorithms may be used as mutation
 * operators.
 */
/* GAevaluate determines the fitness of an entity. */
typedef boolean (*GAevaluate)(population *pop, entity *entity);
/* GAseed initialises the genomic contents of an entity. */
typedef boolean	(*GAseed)(population *pop, entity *adam);
/* GAadapt optimises/performs learning for an entity. */
typedef entity *(*GAadapt)(population *pop, entity *child);
/* GAselect_one selects a single entity from the population. */
typedef boolean (*GAselect_one)(population *pop, entity **mother);
/* GAselect_two selects a pair of entities from the population. */
typedef boolean (*GAselect_two)(population *pop, entity **mother, entity **father);
/* GAmutate introduces a mutation into an entity. */
typedef void    (*GAmutate)(population *pop, entity *mother, entity *daughter);
/* GAcrossover produces two new sets of chromosomes from two parent sets. */
typedef void    (*GAcrossover)(population *pop, entity *mother, entity *father, entity *daughter, entity *son);
/* GAreplace consumes one pending child, discarding it or a resident. */
typedef void    (*GAreplace)(population *pop, entity *child);
/* GArank Compare two entities and return 1, 0, or -1, if alpha should rank higher,
 * they should have equal rank, or beta should rank higher. Population
 * sorting retains the historical shuffle passes for custom callbacks.
 * Only ga_rank_fitness selects the built-in stable merge path. */
typedef int	(*GArank)(population *alphapop, entity *alpha, population *betapop, entity *beta);

/*
 * Alternative heuristic search function operations.
 * 
 * GAtabu_accept     - Tabu-search tabu+aspiration criteria.
 * GAsa_accept       - Simulated Annealing acceptance criteria.
 * GAmutate_allele   - Mutate a single, specified, allele.
 * GAto_double       - Map chromosomal data to double-precision float array.
 * GAfrom_double     - Map chromosomal data from double-precision float array.
 * GAgradient        - Return array of gradients.
 * GAscan_chromosome - Produce next permutation of genome.
 * GAcompare         - Compare two entities and return distance.
 */
typedef boolean	(*GAtabu_accept)(population *pop, entity *putative, entity *tabu);
typedef boolean	(*GAsa_accept)(population *pop, entity *current, entity *trial);
typedef boolean	(*GAmutate_allele)(population *pop, entity *parent, entity *child, const int chromosomeid, const int alleleid);
typedef boolean	(*GAto_double)(population *pop, entity *entity, double *darray);
typedef boolean	(*GAfrom_double)(population *pop, entity *entity, double *darray);
typedef double	(*GAgradient)(population *pop, entity *entity, double *darray, double *varray);
typedef boolean	(*GAscan_chromosome)(population *pop, entity *entity, int enumeration_num);
typedef double	(*GAcompare)(population *pop, entity *alpha, entity *beta);

typedef void (*GAspecificmutate)(int chromo, int point, int *data);

/*
 * Debugging
 */
#ifndef GA_DEBUG
# ifdef DEBUG
#  define GA_DEBUG	DEBUG
# else
#  define GA_DEBUG	0
# endif
#endif

/*
 * Specification of number of processes used in
 * multiprocess functions.
 */
#ifndef GA_NUM_PROCESSES_ENVVAR_STRING
#define GA_NUM_PROCESSES_ENVVAR_STRING  "GAUL_NUM_PROCESSES"
#endif

#ifndef GA_DEFAULT_NUM_PROCESSES
#define GA_DEFAULT_NUM_PROCESSES        8
#endif

/*
 * Specification of number of threads used in
 * multithreaded functions.
 */
#ifndef GA_NUM_THREADS_ENVVAR_STRING
#define GA_NUM_THREADS_ENVVAR_STRING	"GAUL_NUM_THREADS"
#endif

#ifndef GA_DEFAULT_NUM_THREADS
#define GA_DEFAULT_NUM_THREADS		4
#endif

/*
 * Whether simple statistics should be dumped to disk.
 */
#ifndef GA_WRITE_STATS
# if GA_DEBUG > 1
#  define GA_WRITE_STATS	TRUE
# else
#  define GA_WRITE_STATS	FALSE
# endif
#endif

/*
 * Compilation constants.
 */
#define GA_BOLTZMANN_FACTOR	(1.38066e-23)
#define GA_TINY_DOUBLE		(1.0e-9)

/*
 * MPI message tags.
 */
#define GA_TAG_NULL			0

#define GA_TAG_NUMENTITIES		101
#define GA_TAG_ENTITYLEN		102
#define GA_TAG_ENTITYFITNESS		103
#define GA_TAG_ENTITYCHROMOSOME		104

#define GA_TAG_POPSTABLESIZE		201
#define GA_TAG_POPCROSSOVER		202
#define GA_TAG_POPMUTATION		203
#define GA_TAG_POPMIGRATION		204
#define GA_TAG_POPALLELEMUTPROB		205
#define GA_TAG_POPALLELEMININT		206
#define GA_TAG_POPALLELEMAXINT		207
#define GA_TAG_POPALLELEMINDOUBLE	208
#define GA_TAG_POPALLELEMAXDOUBLE	209

/*
 * Entity Structure.
 *
 * FIXME: Make opaque i.e. move definition into ga_core.c
 * Should encourage the use of accessor functions rather than directly tweaking
 * the values in this structure manually.
 */
struct entity_t
  {
  double	fitness;	/* Fitness score. */
  vpointer	*chromosome;	/* The chromosomes (the genotype). */
  vpointer	data;		/* User data containing physical properties. (the phenotype) */

/* Additional stuff for multiobjective optimisation: */
  double	*fitvector;	/* Fitness vector. */
  };

/*
 * Tabu-search parameter structure.
 */
typedef struct
  {
  int		list_length;	/* Length of the tabu-list. */
  int		search_count;	/* Number of local searches initiated at each iteration. */
  GAtabu_accept	tabu_accept;	/* Acceptance function. */
  } ga_tabu_t;

/*
 * Simulated Annealling search parameter structure.
 */
typedef struct
  {
  double	initial_temp;	/* Initial temperature. */
  double	final_temp;	/* Final temperature. */
  double	temp_step;	/* Increment of temperature updates. */
  int		temp_freq;	/* Frequency for temperature updates.
				 * (Or, -1 for smooth transition between Ti and Tf) */
  double	temperature;	/* Current temperature. */
  GAsa_accept	sa_accept;	/* Acceptance criterion function. */
  } ga_sa_t;

/*
 * Hill climbing parameter structure.
 */
typedef struct
  {
  GAmutate_allele	mutate_allele;	/* Allele mutation function. */
  } ga_climbing_t;

/*
 * Simplex parameter structure.
 */
typedef struct
  {
  int		dimensions;	/* Size of double array. */
  double	alpha;		/*  (range: 0=no extrap, 1=unit step extrap, higher OK.) */
  double	beta;		/*  (range: 0=no contraction, 1=full contraction.) */
  double	gamma;		/*  (range: 0=no contraction, 1=full contraction.) */
  double	step;		/* Initial randomisation step (range: >0, 1=unit step randomisation, higher OK.) */
  GAto_double	to_double;	/* Convert chromosome to double array. */
  GAfrom_double	from_double;	/* Convert chromosome from double array. */
  } ga_simplex_t;

/*
 * Deterministic crowding parameter structure.
 */
typedef struct
  {
  GAcompare	compare;	/* Compare two entities (either genomic or phenomic space). */
  } ga_dc_t;

/*
 * Differential evolution parameter structure.
 */
typedef struct
  {
  ga_de_strategy_type	strategy;		/* Selection strategy. */
  ga_de_crossover_type	crossover_method;	/* Crossover strategy. */
  int			num_perturbed;		/* Number to perturb. */
  double		crossover_factor;	/* Crossover ratio. */
  double		weighting_min;		/* Minimum crossover weighting factor. */
  double		weighting_max;		/* Maximum crossover weighting factor. */
  } ga_de_t;

/*
 * Gradient methods parameter structure.
 */
typedef struct
  {
  int		dimensions;	/* Size of double array. */
  double	step_size;	/* Step size, (or initial step size). */
  double	alpha;		/* Step size scale-down factor. */
  double	beta;		/* Step size scale-up factor. */
  GAto_double	to_double;	/* Convert chromosome to double array. */
  GAfrom_double	from_double;	/* Convert chromosome from double array. */
  GAgradient	gradient;	/* Return gradients array. */
  } ga_gradient_t;

/*
 * Systematic search parameter structure.
 */
typedef struct
  {
  GAscan_chromosome	scan_chromosome;	/* Allele searching function. */
  int			chromosome_state;	/* Permutation counter. */
  int			allele_state;		/* Permutation counter. */
  } ga_search_t;

/*
 * Probabilistic sampling parameter structure.
 */
typedef struct
  {
  int			**num_states;		/* Number of states for each allele. */
  } ga_sampling_t;

/*
 * Internal state values for built-in selection operators.
 * Currently used for roulette wheel and SUS selection routines.
 */
typedef struct
  {
  double	mean, stddev, sum;	/* Fitness statistics. */
  double	current_expval;		/* Total of expectancy values. */
  double	minval;			/* Worst fitness value. */
  double	step;			/* Distance between each pointer. */
  double	offset1, offset2;	/* Current pointer offsets. */
  int		marker;			/* The roulette wheel marker. */
  int		num_to_select;		/* Number of individuals to select. */
  int		current1, current2;	/* Currently selected individuals. */
  int		*permutation;		/* Randomly ordered indices. */
  } ga_selectdata_t;


/*
 * Population Structure.
 *
 * FIXME: Make opaque. (I have already written the accessor functions.)
 * IMPORTANT NOTE: If you really must iterate over all entities in
 * a population in external code, loop over entity_iarray... NOT entity_array.
 */
struct population_t
  {
  int		max_size;		/* Current maximum population size. */
  int		stable_size;		/* Requested population size. */
  int		size;			/* Actual population size. */
  int		orig_size;		/* Number of parents (entities at end of previous generation). */
  int		island;			/* Population's island. */
  int		free_index;		/* Next potentially free entity index. */
  int		generation;		/* For ga_population_get_generation(). */

  int		fitness_dimensions;	/* Size of fitness vector (for multiobjective optimisation). */

  MemChunk	*entity_chunk;		/* Buffer for entity structures. */
  entity	**entity_array;		/* The population in id order. */
  entity	**entity_iarray;	/* The population sorted by fitness. */

  int		num_chromosomes;	/* Number of chromosomes in genotype.  FIXME: should be an array of lengths. */
  int		len_chromosomes;	/* Maximum length of each chromosome. */

  vpointer	data;			/* User data. */

  int		select_state;		/* Available to selection algorithms. */
  ga_selectdata_t	selectdata;	/* State values for built-in selection operators. */

/*
 * Special parameters for particular built-in GA operators.
 * FIXME: I don't like how this is currently implemented; need a more
 * elegant approach.
 */
  int		allele_min_integer, allele_max_integer;	/* Range for "integer" alleles. */
  double	allele_min_double, allele_max_double;	/* Range for "double" alleles. */

/*
 * Evolutionary parameters.
 */
  double		crossover_ratio;	/* Chance for crossover. */
  double		mutation_ratio;		/* Chance for mutation. */
  double		migration_ratio;	/* Chance for migration. */
  ga_scheme_type	scheme;			/* Evolutionary scheme. */
  ga_elitism_type	elitism;		/* Elitism mode. */

/*
 * Special (aka miscellaneous) parameters.
 */
  double		allele_mutation_prob;	/* Chance for individual alleles to mutate in certain mutation operators. */

/*
 * Non-evolutionary parameters.
 */
  ga_tabu_t		*tabu_params;		/* Parameters for tabu-search. */
  ga_sa_t		*sa_params;		/* Parameters for simulated annealling. */
  ga_climbing_t		*climbing_params;	/* Parameters for hill climbing. */
  ga_simplex_t		*simplex_params;	/* Parameters for simplex search. */
  ga_dc_t		*dc_params;		/* Parameters for deterministic crowding. */
  ga_de_t		*de_params;		/* Parameters for differential evolution. */
  ga_gradient_t		*gradient_params;	/* Parameters for gradient methods. */
  ga_search_t		*search_params;		/* Parameters for systematic search. */
  ga_sampling_t		*sampling_params;	/* Parameters for probabilistic sampling. */

/*
 * The scoring function and the other callbacks are defined here.
 */
  GAgeneration_hook		generation_hook;
  GAiteration_hook		iteration_hook;

  GAdata_destructor		data_destructor;        /* entity.data destructor */
  GAdata_ref_incrementor	data_ref_incrementor;   /* entity.data reference counter incrementor */

  GAdata_destructor		population_data_destructor;
  GAdata_copy			population_data_copy;

  GAchromosome_constructor	chromosome_constructor;
  GAchromosome_destructor	chromosome_destructor;
  GAchromosome_replicate	chromosome_replicate;
  GAchromosome_to_bytes		chromosome_to_bytes;
  GAchromosome_from_bytes	chromosome_from_bytes;
  GAchromosome_to_string	chromosome_to_string;

  GAevaluate			evaluate;
  GAseed			seed;
  GAadapt			adapt;
  GAselect_one			select_one;
  GAselect_two			select_two;
  GAmutate			mutate;
  GAcrossover			crossover;
  GAreplace			replace;
  GArank			rank;

/*
 * Memory handling.
 */
#ifdef USE_CHROMO_CHUNKS
  MemChunk			*chromoarray_chunk;
  MemChunk			*chromo_chunk;
#endif

/*
 * Execution locks.
 */
  THREAD_LOCK_DECLARE(lock);
#ifdef USE_CHROMO_CHUNKS
  THREAD_LOCK_DECLARE(chromo_chunk_lock);
#endif
  };

/*
 * Constant definitions.
 */

/* Define lower bound on fitness. */
#define GA_MIN_FITNESS			-DBL_MAX

/*
 * Define some default values.
 */
#define GA_DEFAULT_CROSSOVER_RATIO	0.9
#define GA_DEFAULT_MUTATION_RATIO	0.1
#define GA_DEFAULT_MIGRATION_RATIO	0.1

/*
 * Define chance of any given allele being mutated in one mutation
 * operation (only for certain mutation functions).
 */
#define GA_DEFAULT_ALLELE_MUTATION_PROB	0.02

/**********************************************************************
 * Public prototypes.
 **********************************************************************/

/*
 * Functions located in ga_core.c:
 * (Basic entity and population handling)
 */
GAULFUNC population *ga_population_new(	const int stable_size,
				const int num_chromosome,
				const int len_chromosome);
GAULFUNC population *ga_population_clone_empty( population *pop );
GAULFUNC population *ga_population_clone( population *pop );
GAULFUNC int	ga_get_num_populations(void);
GAULFUNC population *ga_get_population_from_id(unsigned int id);
GAULFUNC unsigned int ga_get_population_id(population *pop);
GAULFUNC unsigned int *ga_get_all_population_ids(void);
GAULFUNC population **ga_get_all_populations(void);
GAULFUNC boolean	ga_entity_seed(population *pop, entity *e);
GAULFUNC boolean ga_population_seed(population *pop);
GAULFUNC double	ga_entity_evaluate(population *pop, entity *entity);
GAULFUNC boolean	ga_population_score_and_sort(population *pop);
GAULFUNC boolean	ga_population_sort(population *pop);
GAULFUNC int ga_get_entity_rank(population *pop, entity *e);
GAULFUNC int ga_get_entity_id(population *pop, entity *e);
GAULFUNC entity *ga_get_entity_from_id(population *pop, const unsigned int id);
GAULFUNC entity *ga_get_entity_from_rank(population *pop, const unsigned int rank);
GAULFUNC int	ga_get_entity_rank_from_id(population *pop, int id);
GAULFUNC int	ga_get_entity_id_from_rank(population *pop, int rank);
GAULFUNC boolean	ga_entity_dereference_by_rank(population *pop, int rank);
GAULFUNC boolean ga_entity_dereference(population *p, entity *dying);
GAULFUNC boolean ga_entity_dereference_by_id(population *pop, int id);
GAULFUNC void ga_entity_clear_data(population *p, entity *entity, const int chromosome);
GAULFUNC void ga_entity_blank(population *p, entity *entity);
GAULFUNC entity *ga_get_free_entity(population *pop);
GAULFUNC boolean ga_copy_data(population *pop, entity *dest, entity *src, const int chromosome);
GAULFUNC boolean ga_entity_copy_all_chromosomes(population *pop, entity *dest, entity *src);
GAULFUNC boolean ga_entity_copy_chromosome(population *pop, entity *dest, entity *src, int chromo);
GAULFUNC boolean ga_entity_copy(population *pop, entity *dest, entity *src);
GAULFUNC entity	*ga_entity_clone(population *pop, entity *parent);

#if defined(HAVE_MPI) && !defined(W32_CRIPPLED)
GAULFUNC void ga_population_send_by_mask( population *pop, int dest_node, int num_to_send, boolean *send_mask );
GAULFUNC void ga_population_send_every( population *pop, int dest_node );
GAULFUNC void ga_population_append_receive( population *pop, int src_node );
GAULFUNC population *ga_population_new_receive( int src_node );
GAULFUNC population *ga_population_receive( int src_node );
GAULFUNC void ga_population_send( population *pop, int dest_node );
GAULFUNC void ga_population_send_all( population *pop, int dest_node );
#endif

GAULFUNC entity	*ga_optimise_entity(population *pop, entity *unopt);
GAULFUNC void	ga_population_set_parameters(  population            *pop,
		                       const ga_scheme_type  scheme,
		                       const ga_elitism_type elitism,
		                       const double          crossover,
		                       const double          mutation,
		                       const double          migration);
GAULFUNC void	ga_population_set_scheme(      population            *pop,
		                       const ga_scheme_type  scheme);
GAULFUNC void	ga_population_set_elitism(     population            *pop,
		                       const ga_elitism_type elitism);
GAULFUNC void	ga_population_set_crossover(   population            *pop,
		                       const double          crossover);
GAULFUNC void	ga_population_set_mutation(    population            *pop,
		                       const double          mutation);
GAULFUNC void	ga_population_set_migration(   population            *pop,
		                       const double          migration);
GAULFUNC void	ga_population_set_allele_mutation_prob(   population            *pop,
		                       const double          prob);
GAULFUNC void	ga_population_set_allele_min_integer(   population            *pop,
		                       const int          value);
GAULFUNC void	ga_population_set_allele_max_integer(   population            *pop,
		                       const int          value);
GAULFUNC void	ga_population_set_allele_min_double(   population            *pop,
		                       const double          value);
GAULFUNC void	ga_population_set_allele_max_double(   population            *pop,
		                       const double          value);
GAULFUNC double ga_population_get_crossover(population       *pop);
GAULFUNC double ga_population_get_mutation(population       *pop);
GAULFUNC double ga_population_get_migration(population       *pop);
GAULFUNC double ga_population_get_allele_mutation_prob(population       *pop);
GAULFUNC int ga_population_get_allele_min_integer(population       *pop);
GAULFUNC int ga_population_get_allele_max_integer(population       *pop);
GAULFUNC double ga_population_get_allele_min_double(population       *pop);
GAULFUNC double ga_population_get_allele_max_double(population       *pop);
GAULFUNC ga_scheme_type ga_population_get_scheme(population       *pop);
GAULFUNC ga_elitism_type ga_population_get_elitism(population       *pop);
GAULFUNC population *ga_transcend(unsigned int id);
GAULFUNC unsigned int ga_resurect(population *pop);
GAULFUNC boolean ga_extinction(population *extinct);
GAULFUNC boolean ga_genocide(population *pop, int target_size);
GAULFUNC boolean ga_genocide_by_fitness(population *pop, double target_fitness);
GAULFUNC boolean ga_population_set_data(population *pop, vpointer data);
GAULFUNC boolean ga_population_set_data_managed(population *pop,
                                              vpointer data,
                                              GAdata_destructor population_data_destructor,
                                              GAdata_copy population_data_copy);
GAULFUNC vpointer ga_population_get_data(population *pop);
GAULFUNC boolean ga_entity_set_data(population *pop, entity *e, SLList *data);
GAULFUNC SLList	*ga_entity_get_data(population *pop, entity *e);
GAULFUNC int	ga_population_get_generation(population *pop);
GAULFUNC int	ga_population_get_island(population *pop);

GAULFUNC double	ga_entity_get_fitness(entity *e);
GAULFUNC boolean	ga_entity_set_fitness(entity *e, double fitness);
GAULFUNC int ga_population_get_fitness_dimensions(population *pop);
GAULFUNC boolean ga_population_set_fitness_dimensions(population *pop, int num);
GAULFUNC int	ga_population_get_stablesize(population *pop);
GAULFUNC int	ga_population_get_size(population *pop);
GAULFUNC int	ga_population_get_maxsize(population *pop);
GAULFUNC boolean	ga_population_set_stablesize(population *pop, int stable_size);

GAULFUNC int	ga_funclookup_ptr_to_id(void *func);
GAULFUNC int	ga_funclookup_label_to_id(char *funcname);
GAULFUNC void	*ga_funclookup_label_to_ptr(char *funcname);
GAULFUNC void	*ga_funclookup_id_to_ptr(int id);
GAULFUNC char	*ga_funclookup_id_to_label(int id);
GAULFUNC void	ga_init_openmp( void );

/*
 * Functions located in ga_io.c:
 * Native binary disk I/O. Reads return NULL on failure, writes return FALSE.
 * Restore application callbacks after loading a population.
 */
GAULFUNC boolean ga_population_write(population *pop, char *fname);
GAULFUNC population *ga_population_read(char *fname);
GAULFUNC boolean ga_entity_write(population *pop, entity *entity, char *fname);
GAULFUNC entity *ga_entity_read(population *pop, char *fname);

/*
 * Functions located in ga_select.c:
 * (Selection operators)
 */
GAULFUNC boolean ga_select_one_random(population *pop, entity **mother);
GAULFUNC boolean ga_select_two_random(population *pop, entity **mother, entity **father);
GAULFUNC boolean ga_select_one_every(population *pop, entity **mother);
GAULFUNC boolean ga_select_two_every(population *pop, entity **mother, entity **father);
GAULFUNC boolean	ga_select_one_randomrank(population *pop, entity **mother);
GAULFUNC boolean ga_select_two_randomrank(population *pop, entity **mother, entity **father);
GAULFUNC boolean ga_select_one_bestof2(population *pop, entity **mother);
GAULFUNC boolean ga_select_two_bestof2(population *pop, entity **mother, entity **father);
GAULFUNC boolean ga_select_one_bestof3(population *pop, entity **mother);
GAULFUNC boolean ga_select_two_bestof3(population *pop, entity **mother, entity **father);
GAULFUNC boolean	ga_select_one_roulette( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_roulette( population *pop, entity **mother, entity **father );
GAULFUNC boolean	ga_select_one_roulette_rebased( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_roulette_rebased( population *pop, entity **mother, entity **father );
GAULFUNC boolean	ga_select_one_sus( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_sus( population *pop, entity **mother, entity **father );
GAULFUNC boolean	ga_select_one_sussq( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_sussq( population *pop, entity **mother, entity **father );
GAULFUNC boolean	ga_select_one_aggressive( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_aggressive( population *pop, entity **mother, entity **father );
GAULFUNC boolean	ga_select_one_best( population *pop, entity **mother );
GAULFUNC boolean	ga_select_two_best( population *pop, entity **mother, entity **father );
GAULFUNC boolean ga_select_one_linearrank( population *pop, entity **mother );
GAULFUNC boolean ga_select_two_linearrank( population *pop, entity **mother, entity **father );
GAULFUNC boolean ga_select_one_roundrobin( population *pop, entity **mother );

/*
 * Functions located in ga_crossover.c:
 * (Crossover operators)
 */
GAULFUNC void	ga_crossover_integer_singlepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_integer_doublepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_integer_mean(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_integer_mixing(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_integer_allele_mixing( population *pop,
                                 entity *father, entity *mother,
                                  entity *son, entity *daughter );
GAULFUNC void	ga_crossover_boolean_singlepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_boolean_doublepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_boolean_mixing(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_boolean_allele_mixing( population *pop,
                                 entity *father, entity *mother,
                                  entity *son, entity *daughter );
GAULFUNC void	ga_crossover_char_singlepoints( population *pop,
                                     entity *father, entity *mother,
                                          entity *son, entity *daughter );
GAULFUNC void	ga_crossover_char_doublepoints( population *pop,
                                    entity *father, entity *mother,
                                    entity *son, entity *daughter );
GAULFUNC void	ga_crossover_char_mixing(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_char_allele_mixing( population *pop,
	                                 entity *father, entity *mother,
                                  entity *son, entity *daughter );
GAULFUNC void	ga_crossover_double_singlepoints( population *pop,
                                       entity *father, entity *mother,
                                       entity *son, entity *daughter );
GAULFUNC void	ga_crossover_double_doublepoints( population *pop,
                                        entity *father, entity *mother,
                                       entity *son, entity *daughter );
GAULFUNC void	ga_crossover_double_mixing(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_double_mean(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_double_allele_mixing( population *pop,
                                entity *father, entity *mother,
                                 entity *son, entity *daughter );
GAULFUNC void	ga_crossover_bitstring_singlepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_bitstring_doublepoints(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_bitstring_mixing(population *pop, entity *father, entity *mother, entity *son, entity *daughter);
GAULFUNC void	ga_crossover_bitstring_allele_mixing( population *pop,
                                entity *father, entity *mother,
                                entity *son, entity *daughter );

/*
 * Functions located in ga_mutate.c:
 * (Mutation operators)
 */
GAULFUNC void	ga_mutate_integer_singlepoint_drift(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_integer_singlepoint_randomize(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_integer_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_integer_allpoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_boolean_singlepoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_boolean_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_char_singlepoint_drift(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_char_singlepoint_randomize(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_char_allpoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_char_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_printable_singlepoint_drift(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_printable_singlepoint_randomize(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_printable_allpoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_printable_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_bitstring_singlepoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_bitstring_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_double_singlepoint_drift( population *pop,
                                          entity *father, entity *son );
GAULFUNC void	ga_mutate_double_singlepoint_randomize( population *pop,
                                              entity *father, entity *son );
GAULFUNC void	ga_mutate_double_multipoint(population *pop, entity *father, entity *son);
GAULFUNC void	ga_mutate_double_allpoint(population *pop, entity *father, entity *son);

/*
 * Functions located in ga_seed.c:
 * (Genesis operators)
 */
GAULFUNC boolean	ga_seed_boolean_random(population *pop, entity *adam);
GAULFUNC boolean ga_seed_boolean_zero(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_integer_random(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_integer_zero(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_double_random(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_double_zero(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_double_random_unit_gaussian(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_char_random(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_printable_random(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_bitstring_random(population *pop, entity *adam);
GAULFUNC boolean	ga_seed_bitstring_zero(population *pop, entity *adam);

/*
 * Functions located in ga_replace.c:
 * (Replacement operators)
 */
GAULFUNC void	ga_replace_by_fitness(population *pop, entity *child);
/* Accept any finite score above GA_MIN_FITNESS and insert by pop->rank.
 * Random replacement draws once from the entire current resident prefix. */
GAULFUNC void ga_replace_worst(population *pop, entity *child);
GAULFUNC void ga_replace_random(population *pop, entity *child);

/*
 * Functions located in ga_utility.c:
 * (Miscellaneous support functions)
 */
GAULFUNC void    ga_diagnostics( void ); 
GAULFUNC int	ga_get_major_version( void );
GAULFUNC int	ga_get_minor_version( void );
GAULFUNC int	ga_get_patch_version( void );
/* ga_genesis() is deprecated! Use ga_genesis_integer() instead. */
GAULFUNC population *ga_genesis( const int               population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
/* ga_genesis_int() is deprecated! Use ga_genesis_integer() instead. */
GAULFUNC population *ga_genesis_int( const int           population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC population *ga_genesis_integer( const int           population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC population *ga_genesis_boolean( const int               population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC population *ga_genesis_char( const int               population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC population *ga_genesis_double( const int               population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC population *ga_genesis_bitstring( const int               population_size,
                        const int               num_chromo,
                        const int               len_chromo,
                        GAgeneration_hook       generation_hook,
                        GAiteration_hook        iteration_hook,
                        GAdata_destructor       data_destructor,
                        GAdata_ref_incrementor  data_ref_incrementor,
                        GAevaluate              evaluate,
                        GAseed                  seed,
                        GAadapt                 adapt,
                        GAselect_one            select_one,
                        GAselect_two            select_two,
                        GAmutate                mutate,
                        GAcrossover             crossover,
                        GAreplace               replace,
			vpointer		userdata );
GAULFUNC entity  *ga_allele_search(      population      *pop,
                                const int       chromosomeid,
                                const int       point,
                                const int       min_val, 
                                const int       max_val, 
                                entity          *initial );
GAULFUNC void ga_population_dump(population *pop);
GAULFUNC void ga_entity_dump(population *pop, entity *john);

/*
 * Functions located in ga_stats.c:
 * (Statistics functions)
 */
/* Supply one rule per chromosome, in index order. Zero unused fields.
 * A custom comparator receives two chromosome bases and a zero-based locus.
 * Return 1 for equal, 0 for different, or -1 to abort the measurement. */
typedef enum {
  GA_ALLELE_INTEGER = 1, GA_ALLELE_BOOLEAN, GA_ALLELE_CHAR,
  GA_ALLELE_BIT, GA_ALLELE_DOUBLE, GA_ALLELE_CUSTOM
} ga_allele_kind;
typedef int (*GAallele_equal)(const void *left, const void *right, int locus, void *userdata);
typedef struct {
  ga_allele_kind kind;
  int length;
  double abs_tol;
  double rel_tol;
  GAallele_equal equal;
  void *userdata;
} ga_convergence_rule;
typedef struct {
  uint64_t matches;
  uint64_t comparisons;
  double fraction;
} ga_match_stats;
typedef struct {
  ga_match_stats genotypes;
  ga_match_stats chromosomes;
  ga_match_stats alleles;
} ga_convergence;

/* Return 1 on success (fractions are NaN for fewer than two entities).
 * On error return 0 and leave result unchanged. See docs/public-api.md. */
GAULFUNC int ga_population_convergence(const population *pop, const ga_convergence_rule *rules,
                                       int rule_count, ga_convergence *result);

/* Application-owned stream of objective evaluations. Reset before use.
 * The means and best are defined when samples > 0. See docs/public-api.md. */
typedef enum { GA_STATS_MINIMIZE = 1, GA_STATS_MAXIMIZE = 2 } ga_stats_direction;
typedef struct {
  uint64_t samples;
  uint64_t failures;
  double best;
  double online;
  double offline;
  ga_stats_direction direction;
} ga_fitness_history;

GAULFUNC int ga_fitness_history_reset(ga_fitness_history *history, ga_stats_direction direction);
/* A failed or nonfinite evaluation increments only failures. Return 1
 * for a recorded event, 0 for invalid arguments or counter overflow. */
GAULFUNC int ga_fitness_history_record(ga_fitness_history *history, int success, double value);

GAULFUNC boolean ga_fitness_mean( population *pop, double *average );
GAULFUNC boolean ga_fitness_mean_stddev( population *pop,
                             double *average, double *stddev );
GAULFUNC boolean ga_fitness_stats( population *pop,
                          double *maximum, double *minimum,
                          double *mean, double *median,
                          double *variance, double *stddev,
                          double *kurtosis, double *skew );

/*
 * Functions located in ga_compare.c:
 * (Entity comparison functions)
 */
GAULFUNC double ga_compare_char_hamming(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_char_euclidean(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_integer_hamming(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_integer_euclidean(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_double_hamming(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_double_euclidean(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_boolean_hamming(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_boolean_euclidean(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_bitstring_hamming(population *pop, entity *alpha, entity *beta);
GAULFUNC double ga_compare_bitstring_euclidean(population *pop, entity *alpha, entity *beta);

/*
 * Functions located in ga_rank.c:
 * (Entity comparison functions)
 */
GAULFUNC int ga_rank_fitness(population *alphapop, entity *alpha, population *betapop, entity *beta);

/* ga_optim.c */
GAULFUNC void	 ga_attach_mpi_slave( population *pop );
GAULFUNC void	 ga_detach_mpi_slaves(void);

GAULFUNC int	ga_evolution(	population		*pop,
			const int		max_generations );
GAULFUNC int	ga_evolution_mp(	population		*pop,
			const int		max_generations );
GAULFUNC int	ga_evolution_mpi(	population		*pop,
			const int		max_generations );
GAULFUNC int	ga_evolution_forked(	population		*pop,
			const int		max_generations );
GAULFUNC int	ga_evolution_threaded(	population		*pop,
			const int		max_generations );
GAULFUNC int	ga_evolution_steady_state(	population		*pop,
			const int		max_iterations );
GAULFUNC int	ga_evolution_archipelago( const int num_pops,
                        population              **pops,
                        const int               max_generations );
GAULFUNC int	ga_evolution_archipelago_forked( const int num_pops,
                        population              **pops,
                        const int               max_generations );
GAULFUNC int	ga_evolution_archipelago_threaded( const int num_pops,
                        population              **pops,
                        const int               max_generations );
GAULFUNC int	ga_evolution_archipelago_mp( const int num_pops,
                        population              **pops,
                        const int               max_generations );
GAULFUNC int	ga_evolution_archipelago_mpi( const int num_pops,
                        population              **pops,
                        const int               max_generations );

/* ga_chromo.c */
GAULFUNC boolean ga_chromosome_integer_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_integer_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_integer_replicate( const population *pop,
                                      entity *parent, entity *child,
                                      const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_integer_to_bytes(const population *pop, entity *joe,
                                     gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_integer_from_bytes(const population *pop, entity *joe, gaulbyte *bytes);
GAULFUNC char *ga_chromosome_integer_to_string(const population *pop, const entity *joe, char *text, size_t *textlen);

GAULFUNC boolean ga_chromosome_boolean_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_boolean_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_boolean_replicate( const population *pop,
                                      entity *parent, entity *child,
                                      const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_boolean_to_bytes(const population *pop, entity *joe,
                                    gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_boolean_from_bytes(const population *pop, entity *joe, gaulbyte *bytes);
GAULFUNC char *ga_chromosome_boolean_to_string(const population *pop, const entity *joe, char *text, size_t *textlen);

GAULFUNC boolean ga_chromosome_double_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_double_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_double_replicate( const population *pop,
                                      entity *parent, entity *child,
                                      const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_double_to_bytes(const population *pop, entity *joe,
                                    gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_double_from_bytes(const population *pop, entity *joe, gaulbyte *bytes);
GAULFUNC char *ga_chromosome_double_to_string(const population *pop, const entity *joe, char *text, size_t *textlen);

GAULFUNC boolean ga_chromosome_char_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_char_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_char_replicate( const population *pop,
                                      entity *parent, entity *child,
                                      const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_char_to_bytes(const population *pop, entity *joe,
                                    gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_char_from_bytes(const population *pop, entity *joe, gaulbyte *bytes);
GAULFUNC char *ga_chromosome_char_to_string(const population *pop, const entity *joe, char *text, size_t *textlen);

GAULFUNC boolean ga_chromosome_bitstring_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_bitstring_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_bitstring_replicate( const population *pop, entity *parent, entity *child, const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_bitstring_to_bytes(const population *pop, entity *joe, gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_bitstring_from_bytes(const population *pop, entity *joe, gaulbyte *bytes);
GAULFUNC char *ga_chromosome_bitstring_to_string(const population *pop, const entity *joe, char *text, size_t *textlen);

/* Owned variable-length lists. The application keeps the configuration and
 * userdata alive for the population and its clones. See docs/public-api.md. */
typedef void *(*GAlist_copy)(const void *value, void *userdata);
typedef void (*GAlist_release)(void *value, void *userdata);
typedef uint32_t (*GAlist_encode)(const void *value, gaulbyte *buffer, uint32_t capacity, void *userdata);
typedef void *(*GAlist_decode)(const gaulbyte *buffer, uint32_t length, void *userdata);
typedef struct {
  GAlist_copy copy;
  GAlist_release release;
  GAlist_encode encode;
  GAlist_decode decode;
  void *userdata;
  uint32_t schema;
  uint32_t max_bytes;
} ga_list_config;

GAULFUNC population *ga_list_population_new(int size, int chromosomes, int limit, ga_list_config *config);
GAULFUNC int ga_list_insert(population *pop, entity *item, int chromosome, int index, const void *value);
GAULFUNC int ga_list_remove(population *pop, entity *item, int chromosome, int index);
GAULFUNC int ga_list_swap(population *pop, entity *item, int chromosome, int first, int second);
GAULFUNC int ga_list_crossover(population *pop, entity *mother, entity *father, entity *daughter,
                               entity *son, int chromosome, int maternal_cut, int paternal_cut);
GAULFUNC void ga_mutate_list_swap(population *pop, entity *parent, entity *child);
GAULFUNC void ga_crossover_list_singlepoints(population *pop, entity *mother, entity *father,
                                             entity *daughter, entity *son);
GAULFUNC int ga_list_entity_write(const population *pop, const entity *item, const char *path);
GAULFUNC entity *ga_list_entity_read(population *pop, const char *path);
GAULFUNC int ga_list_population_write(const population *pop, const char *path);
GAULFUNC int ga_list_population_read(population *pop, const char *path);

/* Ordered binary trees. Root index 0, missing child -1. The generator
 * lends its array and values until GAUL has copied them. */
typedef struct {
  const void *value;
  int left;
  int right;
} ga_tree_node;
typedef struct {
  int max_nodes;
  int max_depth;
} ga_tree_limit;
typedef const ga_tree_node *(*GAtree_generate)(int chromosome, int max_nodes, int max_depth,
                                               int *count, void *userdata);
typedef struct {
  ga_list_config values;
  const ga_tree_limit *limits;
  GAtree_generate generate;
} ga_tree_config;

GAULFUNC population *ga_tree_population_new(int size, int chromosomes, ga_tree_config *config);
GAULFUNC int ga_tree_set(population *pop, entity *item, int chromosome, const ga_tree_node *nodes, int count);
GAULFUNC const ga_tree_node *ga_tree_nodes(const population *pop, const entity *item, int chromosome, int *count);
GAULFUNC boolean ga_seed_tree(population *pop, entity *item);
GAULFUNC void ga_mutate_tree_subtree(population *pop, entity *parent, entity *child);
GAULFUNC int ga_tree_crossover(population *pop, entity *mother, entity *father, entity *daughter,
                               entity *son, int chromosome, int maternal_root, int paternal_root);
GAULFUNC void ga_crossover_tree_subtrees(population *pop, entity *mother, entity *father,
                                        entity *daughter, entity *son);
GAULFUNC int ga_tree_entity_write(const population *pop, const entity *item, const char *path);
GAULFUNC entity *ga_tree_entity_read(population *pop, const char *path);
GAULFUNC int ga_tree_population_write(const population *pop, const char *path);
GAULFUNC int ga_tree_population_read(population *pop, const char *path);

/* Historical list hooks own nodes only. */
GAULFUNC boolean ga_chromosome_list_allocate(population *pop, entity *embryo);
GAULFUNC void ga_chromosome_list_deallocate(population *pop, entity *corpse);
GAULFUNC void ga_chromosome_list_replicate( const population *pop, entity *parent, entity *child, const int chromosomeid );
GAULFUNC unsigned int ga_chromosome_list_to_bytes(const population *pop, entity *joe, gaulbyte **bytes, unsigned int *max_bytes);
GAULFUNC void ga_chromosome_list_from_bytes( const population *pop, entity *joe, gaulbyte *bytes );
GAULFUNC char *ga_chromosome_list_to_string( const population *pop, const entity *joe, char *text, size_t *textlen);

/* ga_bitstring.c */
GAULFUNC gaulbyte *ga_bit_new( int length );
GAULFUNC void ga_bit_free( gaulbyte *bstr );
GAULFUNC void ga_bit_set( gaulbyte *bstr, int n );
GAULFUNC void ga_bit_clear( gaulbyte *bstr, int n );
GAULFUNC void ga_bit_invert( gaulbyte *bstr, int n );
GAULFUNC boolean ga_bit_get( gaulbyte *bstr, int n );
GAULFUNC void ga_bit_randomize( gaulbyte *bstr, int n );
GAULFUNC void ga_bit_copy( gaulbyte *dest, gaulbyte *src, int ndest, int nsrc, int length );
GAULFUNC size_t ga_bit_sizeof( int length );
GAULFUNC gaulbyte *ga_bit_clone( gaulbyte *dest, gaulbyte *src, int length );

/* Integer conversion. */
GAULFUNC unsigned int ga_bit_decode_binary_uint( gaulbyte *bstr, int n, int length );
GAULFUNC void ga_bit_encode_binary_uint( gaulbyte *bstr, int n, int length, unsigned int value );
GAULFUNC int ga_bit_decode_binary_int( gaulbyte *bstr, int n, int length );
GAULFUNC void ga_bit_encode_binary_int( gaulbyte *bstr, int n, int length, int value );
GAULFUNC int ga_bit_decode_gray_int( gaulbyte *bstr, int n, int length );
GAULFUNC void ga_bit_encode_gray_int( gaulbyte *bstr, int n, int length, int value );
GAULFUNC unsigned int ga_bit_decode_gray_uint( gaulbyte *bstr, int n, int length );
GAULFUNC void ga_bit_encode_gray_uint( gaulbyte *bstr, int n, int length, unsigned int value );

/* Real conversion. Each field occupies 2..64 bits including a sign bit.
 * Supply mantissa + exponent writable/readable bits starting at n >= 0.
 * For frexp(value, &power), abs(power) must fit exponent-1 magnitude bits.
 * The mantissa rounds down in steps of 2^(power+1-mantissa), limited to
 * the largest representable magnitude. Zero is encoded as all zero bits.
 * On error set errno: EINVAL for invalid fields, EDOM for nonfinite input,
 * ERANGE for an exponent that does not fit. Failed encodes leave bits
 * unchanged. Invalid decode arguments return zero. Decoding an overflowing
 * magnitude saturates at signed DBL_MAX and sets ERANGE. */
GAULFUNC double ga_bit_decode_binary_real( gaulbyte *bstr, int n, int mantissa, int exponent );
GAULFUNC void ga_bit_encode_binary_real( gaulbyte *bstr, int n, int mantissa, int exponent, double value );
GAULFUNC double ga_bit_decode_gray_real( gaulbyte *bstr, int n, int mantissa, int exponent );
GAULFUNC void ga_bit_encode_gray_real( gaulbyte *bstr, int n, int mantissa, int exponent, double value );

/* Test. */
GAULFUNC boolean ga_bit_test( void );

/* ga_climbing.c */
GAULFUNC void ga_population_set_hillclimbing_parameters(population *pop, GAmutate_allele mutate_allele);
GAULFUNC int ga_next_ascent_hillclimbing(population *pop, entity *initial, const int max_iterations);
GAULFUNC int ga_random_ascent_hillclimbing(population *pop, entity *initial, const int max_iterations);

/* ga_de.c */
GAULFUNC void ga_population_set_differentialevolution_parameters( population *pop,
                                                         const ga_de_strategy_type strategy,
                                                         const ga_de_crossover_type crossover,
                                                         const int num_perturbed,
                                                         const double weighting_min,
                                                         const double weighting_max,
                                                         const double crossover_factor );
GAULFUNC int ga_differentialevolution(    population              *pop,
	        const int               max_generations );

/* ga_deterministiccrowding.c */
GAULFUNC void ga_population_set_deterministiccrowding_parameters( population		*pop,
                                                         const GAcompare	compare );
GAULFUNC int ga_deterministiccrowding(    population              *pop,
	        const int               max_generations );

/* ga_gradient.c */
GAULFUNC void ga_population_set_gradient_parameters( population		*pop,
                                        const GAto_double	to_double,
                                        const GAfrom_double	from_double,
                                        const GAgradient	gradient,
					const int		dimensions,
					const double		step_size);
GAULFUNC int ga_steepestascent(    population              *pop,
		entity                  *initial,
	        const int               max_iterations );
GAULFUNC int ga_steepestascent_double(    population              *pop,
		entity                  *initial,
	        const int               max_iterations );

/* ga_aco.c: sequential ant colony search for a symmetric TSP. */
typedef enum {
  GA_ACO_OK = 0, GA_ACO_NO_TOUR = 1, GA_ACO_INVALID = 2, GA_ACO_NO_MEMORY = 3
} ga_aco_status;

typedef struct {
  double evaporation;
  uint32_t seed;
  uint32_t ants;
  uint32_t attempts;
  uint32_t two_opt_tours;
  uint32_t two_opt_probes;
} ga_aco_tsp_options;

typedef struct {
  uint64_t cost;
  uint64_t probes;
  uint64_t moves;
  uint32_t attempts;
  uint32_t feasible;
  uint32_t best_attempt;
} ga_aco_tsp_result;

/* Initialize before overriding fields. NULL options in ga_aco_tsp use
 * seed 0, 8 ants per batch, 2048 attempts, evaporation 0.25 and no 2-opt. */
GAULFUNC void ga_aco_tsp_defaults(ga_aco_tsp_options *options);

/* Row-major n by n matrix, zero diagonal, -1 for missing edges.
 * Counts are in elements. Supply distinct buffers. On success tour holds
 * n zero-based cities with implicit return. NO_TOUR reports exhausted
 * attempts, not proof of infeasibility. See docs/aco-api.md. */
GAULFUNC ga_aco_status ga_aco_tsp(int n, const int *weights, size_t weight_count,
                                 const ga_aco_tsp_options *options,
                                 int *tour, size_t tour_capacity,
                                 ga_aco_tsp_result *result);

/* Sequential PSO. See docs/pso-api.md for the full contract.
 * Create copies bounds and options, borrows userdata and evaluates nothing.
 * Run adds evaluations. Step finishes the current pass, including the
 * initial pass. Get_result copies dimensions doubles to caller storage. */
typedef struct ga_pso_context ga_pso_context;

typedef enum {
    GA_PSO_OK = 0, GA_PSO_TARGET, GA_PSO_CANCELLED, GA_PSO_EMPTY,
    GA_PSO_INVALID, GA_PSO_NO_MEMORY, GA_PSO_OVERFLOW,
    GA_PSO_BAD_SCORE, GA_PSO_NUMERIC_ERROR
} ga_pso_status;

typedef enum { GA_PSO_CLASSIC, GA_PSO_SELECTED } ga_pso_profile;
typedef enum { GA_PSO_MINIMIZE, GA_PSO_MAXIMIZE } ga_pso_direction;
typedef enum { GA_PSO_BUILTIN, GA_PSO_MT19937 } ga_pso_generator;
typedef enum { GA_PSO_CLAMP, GA_PSO_REFLECT } ga_pso_boundary;
typedef enum { GA_PSO_NO_RESTART, GA_PSO_PARTIAL, GA_PSO_ELITE, GA_PSO_JUMP } ga_pso_restart;

typedef struct {
    double best_value;
    uint64_t evaluations;
    uint64_t sweeps;
    uint64_t best_evaluation;
    uint64_t first_hit;
    uint64_t restarts;
    uint64_t replacements;
} ga_pso_result;

typedef double (*ga_pso_objective)(const double *position,
                                   size_t dimensions, void *userdata);
typedef int (*ga_pso_progress)(const ga_pso_result *result, void *userdata);

typedef struct {
    size_t particles;
    double inertia;
    double cognitive;
    double social;
    double velocity_limit;
    double target;
    int use_target;
    uint32_t seed;
    ga_pso_direction direction;
    ga_pso_generator generator;
    ga_pso_boundary boundary;
    ga_pso_restart restart;
    ga_pso_progress progress;
} ga_pso_options;

GAULFUNC ga_pso_status ga_pso_defaults(ga_pso_options *options,
                                       ga_pso_profile profile);
GAULFUNC ga_pso_status ga_pso_create(ga_pso_context **out, size_t dimensions,
                                     const double *lower, const double *upper,
                                     ga_pso_objective objective, void *userdata,
                                     const ga_pso_options *options);
GAULFUNC ga_pso_status ga_pso_run(ga_pso_context *ctx, uint64_t evaluations);
GAULFUNC ga_pso_status ga_pso_step(ga_pso_context *ctx);
GAULFUNC ga_pso_status ga_pso_get_result(const ga_pso_context *ctx,
                                         ga_pso_result *result,
                                         double *position, size_t capacity);
/* Configure Elite or Jump before the first evaluation. See docs/pso-api.md. */
GAULFUNC ga_pso_status ga_pso_set_restart_limits(ga_pso_context *ctx,
                                                 uint64_t stagnation,
                                                 double relative_gain,
                                                 uint64_t probes);
GAULFUNC ga_pso_status ga_pso_get_jump_counts(const ga_pso_context *ctx,
                                              uint64_t *probes, uint64_t *accepted);
GAULFUNC void ga_pso_destroy(ga_pso_context *ctx);

/* Resumable local search. See docs/pso-api.md. A positive step is in
 * coordinate units. NULL options select minimisation and built-in seed 0. */
typedef struct ga_local_context ga_local_context;
typedef enum { GA_LOCAL_SIMPLEX, GA_LOCAL_HILL } ga_local_method;
typedef struct {
    double target;
    int use_target;
    uint32_t seed;
    ga_pso_direction direction;
    ga_pso_generator generator;
    ga_pso_progress progress;
} ga_local_options;

GAULFUNC ga_pso_status ga_local_create(ga_local_context **out, size_t dimensions,
                                       const double *lower, const double *upper,
                                       const double *start, ga_local_method method,
                                       double step, ga_pso_objective objective,
                                       void *userdata, const ga_local_options *options);
GAULFUNC ga_pso_status ga_local_run(ga_local_context *ctx, uint64_t evaluations);
GAULFUNC ga_pso_status ga_local_get_result(const ga_local_context *ctx,
                                           ga_pso_result *result,
                                           double *position, size_t capacity);
GAULFUNC void ga_local_destroy(ga_local_context *ctx);

/* Between complete passes only. Reuse the evaluated leader and charge
 * each new objective call to the swarm's cumulative evaluation count. */
GAULFUNC ga_pso_status ga_pso_refine(ga_pso_context *ctx, ga_local_method method,
                                     double step, uint64_t evaluations);

/* ga_randomsearch.c */
GAULFUNC int ga_random_search(population *pop, entity *initial, const int max_iterations);

/* ga_sa.c */
GAULFUNC boolean ga_sa_boltzmann_acceptance(population *pop, entity *original, entity *putative);
GAULFUNC boolean ga_sa_linear_acceptance(population *pop, entity *original, entity *putative);
GAULFUNC void ga_population_set_sa_temperature(population *pop, const double temp);
GAULFUNC double ga_population_get_sa_temperature(population *pop);
GAULFUNC void ga_population_set_sa_parameters(population *pop, GAsa_accept sa_accept, const double initial_temp, const double final_temp, const double temp_step, const int temp_freq);
GAULFUNC int ga_sa(population *pop, entity *initial, const int max_iterations);

/* ga_similarity.c */
/*
 * Historical declarations only. These functions are not exported.
 */
boolean	ga_compare_genome(population *pop, entity *alpha, entity *beta);
double	ga_genome_euclidean_similarity(population *pop, entity *alpha, entity *beta);
int	ga_count_match_alleles(const int length, const int *alpha, const int *beta);
double	ga_genome_hamming_similarity(population *pop, entity *alpha, entity *beta);

/*
 * Prototypes.
 */
GAULFUNC double	ga_similarity_bitstring_tanimoto(const population *pop,
                                  const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_bitstring_dice(const population *pop,
                                  const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_bitstring_hamming(const population *pop,
                                  const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_bitstring_euclidean(const population *pop,
                                  const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_bitstring_cosine(const population *pop,
                                  const entity *alpha, const entity *beta);

GAULFUNC int ga_similarity_bitstring_count_1_alleles( const population *pop,
                                      const entity *alpha, const int chromosomeid );
GAULFUNC int ga_similarity_bitstring_count_match_alleles( const population *pop,
                                      const entity *alpha, const entity *beta,
                                      const int chromosomeid );
GAULFUNC int ga_similarity_bitstring_count_and_alleles( const population *pop,
                                      const entity *alpha, const entity *beta,
                                      const int chromosomeid );
GAULFUNC int ga_similarity_integer_count_match_alleles( const population *pop,
                                      const entity *alpha, const entity *beta,
                                      const int chromosomeid );

GAULFUNC double	ga_similarity_double_tanimoto(const population *pop,
                                  const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_double_dice(const population *pop,
                                      const entity *alpha, const entity *beta);
GAULFUNC double	ga_similarity_double_cosine(const population *pop,
                                      const entity *alpha, const entity *beta);
GAULFUNC int ga_similarity_double_count_match_alleles( const population *pop,
                                      const entity *alpha, const entity *beta,
                                      const int chromosomeid );

/* ga_simplex.c */
GAULFUNC void ga_population_set_simplex_parameters( population		*pop,
					const int		dimensions,
					const double		step,
                                        const GAto_double	to_double,
                                        const GAfrom_double	from_double);
GAULFUNC int ga_simplex( population              *pop,
		entity                  *initial,
	        const int               max_iterations );
GAULFUNC int ga_simplex_double( population              *pop,
		entity                  *initial,
	        const int               max_iterations );

/* ga_systematicsearch.c */
GAULFUNC void ga_population_set_search_parameters( population              *pop,
                                        GAscan_chromosome	scan_chromosome);
GAULFUNC int ga_search(population *pop, entity *initial);

/* ga_tabu.c */
GAULFUNC boolean ga_tabu_check_integer(  population      *pop,
                  entity          *putative,
                  entity          *tabu);
GAULFUNC boolean ga_tabu_check_boolean(  population      *pop,
                  entity          *putative,
                  entity          *tabu);
GAULFUNC boolean ga_tabu_check_char(  population      *pop,
                  entity          *putative,
                  entity          *tabu);
GAULFUNC boolean ga_tabu_check_double(  population      *pop,
                  entity          *putative,
                  entity          *tabu);
GAULFUNC boolean ga_tabu_check_bitstring(  population      *pop,
                  entity          *putative,
                  entity          *tabu);
GAULFUNC void ga_population_set_tabu_parameters( population              *pop,
                      GAtabu_accept           tabu_accept,
                      const int               list_length,
                      const int               search_count);
GAULFUNC int ga_tabu(    population              *pop,
		entity                  *initial,
	        const int               max_iterations );

/* The non-S-Lang build provides a compatibility stub. */
GAULFUNC boolean ga_intrinsic_sladd(void);

GAUL_END_DECLS

#endif /* GAUL_H_INCLUDED */
