// Assignment 5 - Question 3

#include <stdio.h>
#include <stdlib.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>

// assuming command line user input follows this order:
// RS_len, nr_pages, nr_frames, ext, pp, trans, seed
#define NR_PARAMS 7
#define TRACE 0

// intitialize data structures
static int *m  = NULL; // physical memory where m[f] = page in frame f, -1 = empty
static int *q  = NULL; // LRU queue where q[0] = least recently used, q[q_len-1] = most recent used
static int *rb = NULL; // reference bits for second chance
static int nr_frames;  // number of frames in physical memory
static int q_len;      // number of entries currently in LRU queue
static int fifo_ptr;   // pointer to the next frame to replace for FIFO
static int sch_ptr;    // pointer to clock hand for second chance

// helper function to generate a random integer in the range [lo, hi] inclusive
static int random_integer(int lo, int hi)
{
    return lo + rand() % (hi - lo + 1);
}

// helper function to generate a reference string (per given pseudocode)
static int *gen_RS(int RS_len, int nr_pages, int ext, int pp, int trans)
{
    int loc = 0, count = 0, j;
    int *rs = malloc(sizeof(int) * RS_len);
    if (!rs) { perror("malloc"); exit(1); }

    while (count < RS_len) {
        for (j = 0; j < ext * pp; j++) {
            rs[count] = random_integer(0, ext) + loc;
            count++;
            if (count == RS_len)
                break;
        }
        if (random_integer(0, 99) < trans) {
            loc = random_integer(0, nr_pages - ext - 1);
        } else {
            loc = loc + 1;
            if (loc + ext == nr_pages)
                loc = 0;
        }
    }
    return rs;
}

// helper function to initilize physical memory and supporting data structures
void init_m(void)
{
    int f;
    for (f = 0; f < nr_frames; f++) {
        m[f]  = -1;
        q[f]  = -1;
        rb[f] = 0;
    }
    q_len = 0;
    fifo_ptr = 0;
    sch_ptr = 0;
}

// helper function to check if a page is found in physical memory
// return the frame holding page, or -1 if page not found in physical memory
int pagefound(int page)
{
    int f;
    for (f = 0; f < nr_frames; f++)
        if (m[f] == page)
            return f;
    return -1;
}

// helper functions to print the contents in physical memory
void print_m(void)
{
    int f;
    printf("  M : [");
    for (f = 0; f < nr_frames; f++) {
        if (m[f] < 0) printf("  -");
        else          printf(" %2d", m[f]);
    }
    printf(" ]\n");
}

// helper functions to print the contents in the LRU queue
void print_q(void)
{
    int i;
    printf("  Q : [");
    for (i = 0; i < q_len; i++)
        printf(" %2d", q[i]);
    printf(" ]  (LRU -> MRU)\n");
}

// helper functions to print the contents in reference bits
void print_rb(void)
{
    int f;
    printf("  RB: [");
    for (f = 0; f < nr_frames; f++)
        printf(" %2d", rb[f]);
    printf(" ]  hand=%d\n", sch_ptr);
}

// FIFO call on a page fault (page not in memory)
// put page in the oldest frame (round robin)
void FIFO_repl(int page)
{
    m[fifo_ptr] = page;
    fifo_ptr = (fifo_ptr + 1) % nr_frames;
}

// helper function for LRU to remove q[i] from q[]
static void q_remove(int i)
{
    for (; i < q_len - 1; i++)
        q[i] = q[i + 1];
    q_len--;
}

// LRU call on a page hit (page found in memory)
// move page to the most recently used end (rightmost) of q[]
static void LRU_touch(int page)
{
    int i;
    for (i = 0; i < q_len; i++)
        if (q[i] == page) { q_remove(i); break; }
    q[q_len++] = page;
}

// LRU call on a page fault (page not in memory)
// remove the least recently used page (lrupage)if memory is full
void LRU_repl(int page)
{
    int f;
    if (q_len < nr_frames) {
        f = pagefound(-1);
    } else {
        int lrupage = q[0];
        q_remove(0);
        f = pagefound(lrupage);
    }
    m[f] = page;
    q[q_len++] = page;
}

// SCH call on a page fault (page not in memory)
// skip frames whose rb=1, put page in the first frame whose rb=0 
void SCH_repl(int page)
{
    while (m[sch_ptr] != -1 && rb[sch_ptr] == 1) {
        rb[sch_ptr] = 0;
        sch_ptr = (sch_ptr + 1) % nr_frames;
    }
    m[sch_ptr]  = page;
    rb[sch_ptr] = 1;
    sch_ptr = (sch_ptr + 1) % nr_frames;
}

// SIMULATION DRIVER --- NEEDS FIXES !!!
enum { ALG_FIFO, ALG_LRU, ALG_SCH };

static int simulate(int alg, const int *rs, int RS_len)
{
    int i, f, faults = 0;
    const char *name[] = { "FIFO", "LRU", "2nd chance" };

    init_m();
    if (TRACE) printf("\n=== Trace: %s ===\n", name[alg]);

    for (i = 0; i < RS_len; i++) {
        int page = rs[i];
        f = pagefound(page);
        
        // page hit
        if (f >= 0) {
            if (alg == ALG_LRU) LRU_touch(page);
            else if (alg == ALG_SCH) rb[f] = 1;
        }
        // page fault
        else {
            faults++;
            if (alg == ALG_FIFO)     FIFO_repl(page);
            else if (alg == ALG_LRU) LRU_repl(page);
            else                     SCH_repl(page);
        }

        if (TRACE) {
            printf("ref %d: page %d %s\n", i, page, f >= 0 ? "hit" : "FAULT");
            print_m();
            if (alg == ALG_LRU) print_q();
            if (alg == ALG_SCH) print_rb();
        }
    }
    return faults;
}

// needs replace with commandline input --- NEEDS FIXES !!!
static void print_usage(const char *prog)
{
    fprintf(stderr, "Usage: %s RS_len nr_pages nr_frames ext pp trans seed.\n", prog);
    fprintf(stderr, "Example: %s 10000 10000 10 10 20 10 42\n", prog);
}

// helper function to check if input values have separators other than whitespaces
// returns 0 if inputs valid, 1 if input values are joined with non-whitespace separators
static int has_bad_separator(const char *s)
{
    int seen_digit = 0, seen_sep_after_digit = 0;
    for (; *s; s++) {
        if (isdigit((unsigned char)*s)) {
            if (seen_sep_after_digit)
                return 1;
            seen_digit = 1;
        } else if (seen_digit) {
            seen_sep_after_digit = 1;
        }
    }
    return 0;
}

// helper function to check if input values are non-negative integers
// returns 0 if input are non-negative (valid), -1 otherwise (invalid)
static int parse_int(const char *s, int *out)
{
    char *end;
    long v;
    const char *p;

    if (*s == '\0')
        return -1;
    for (p = s; *p; p++)
        if (!isdigit((unsigned char)*p))
            return -1;

    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

int main(int argc, char *argv[])
{
    const char *names[NR_PARAMS] = {
        "RS_len", "nr_pages", "nr_frames", "ext", "pp", "trans", "seed"
    };
    int vals[NR_PARAMS];
    int RS_len, nr_pages, ext, pp, trans, seed;
    int nr_given = argc - 1;
    int i;
    int *rs;

    // raise error when input values are separated by non-whitespaces
    for (i = 1; i < argc; i++) {
        if (has_bad_separator(argv[i])) {
            fprintf(stderr, "Error: Invalid input \"%s\".\n", argv[i]);
            fprintf(stderr, "Please separate input values using a space character.\n");
            print_usage(argv[0]);
            return 1;
        }
    }

    // raise error when input values are not of the 7 required parameters
    if (nr_given < NR_PARAMS) {
        fprintf(stderr, "Error: Too few input values (%d given, %d required).\n",
                nr_given, NR_PARAMS);
        fprintf(stderr, "Please input: RS_len nr_pages nr_frames ext pp trans seed.\n");
        print_usage(argv[0]);
        return 1;
    }
    if (nr_given > NR_PARAMS) {
        fprintf(stderr, "Error: Too many input values (%d given, %d required).\n",
                nr_given, NR_PARAMS);
        fprintf(stderr, "Please input: RS_len nr_pages nr_frames ext pp trans seed.\n");
        print_usage(argv[0]);
        return 1;
    }

    // raise error when input values are not non-negative integers (invalid)
    for (i = 0; i < NR_PARAMS; i++) {
        if (parse_int(argv[i + 1], &vals[i]) != 0) {
            fprintf(stderr, "Error: %s = \"%s\" is not a non-negative integer.\n",
                    names[i], argv[i + 1]);
            print_usage(argv[0]);
            return 1;
        }
    }

    RS_len    = vals[0];
    nr_pages  = vals[1];
    nr_frames = vals[2];
    ext       = vals[3];
    pp        = vals[4];
    trans     = vals[5];
    seed      = vals[6];

    // parameter validation checks
    if (RS_len <= 0 || nr_frames <= 0 || ext <= 0 || pp <= 0) {
        fprintf(stderr, "Error: RS_len, nr_frames, ext and pp must be greater than 0.\n");
        return 1;
    }
    if (ext >= nr_pages) {
        fprintf(stderr, "Error: ext must be smaller than nr_pages.\n");
        return 1;
    }
    if (trans > 100) {
        fprintf(stderr, "Error: trans must be between 0 and 100.\n");
        return 1;
    }

    printf("Parameters: RS_len=%d nr_pages=%d nr_frames=%d ext=%d pp=%d trans=%d seed=%d\n",
           RS_len, nr_pages, nr_frames, ext, pp, trans, seed);

    m  = malloc(sizeof(int) * nr_frames);
    q  = malloc(sizeof(int) * nr_frames);
    rb = malloc(sizeof(int) * nr_frames);
    if (!m || !q || !rb) { perror("malloc"); return 1; }

    // use input seed to generate reference string
    srand((unsigned int)seed);
    rs = gen_RS(RS_len, nr_pages, ext, pp, trans);

    printf("Number of page faults using FIFO = %d\n", simulate(ALG_FIFO, rs, RS_len));
    printf("Number of page faults using LRU = %d\n", simulate(ALG_LRU,  rs, RS_len));
    printf("Number of page faults using 2nd chance = %d\n", simulate(ALG_SCH,  rs, RS_len));

    // free up allocated memory
    free(rs); free(m); free(q); free(rb);
    return 0;
}