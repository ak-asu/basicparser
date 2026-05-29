#ifndef __PARSER_H__
#define __PARSER_H__

#include <string>
#include <vector>
#include "lexer.h"

using namespace std;

#define MEMORY_BLOCK_SIZE 1000

typedef enum { NO_ERROR = 0, DUPLICATE_POLY,
    INVALID_MONO, UNDECLARED_POLY, WRONG_NUM_ARGS,
} SemanticErrorCode;
typedef enum { INPUT_TYPE = 1, OUTPUT_TYPE, ASSIGN_TYPE } StatementType;
typedef enum { VAR = 1, TERM_LIST } PrimaryType;
typedef enum { NUMARG = 1, IDARG, POLYEVALARG } PolyEvalArgType;

struct poly_header_t {
    Token name;
    vector<Token> id_list;
};
struct poly_decl_t {
    struct poly_header_t header;
    struct term_list_t* body;
};
struct poly_eval_arg_t {
    PolyEvalArgType kind;
    int value = 0;
    int index = -1;
    struct poly_eval_t* pe = nullptr;
};
struct poly_eval_t {
    int index = -1;
    vector<poly_eval_arg_t> arguments;
};
struct primary_t {
    PrimaryType kind;
    int var = -1;
    struct term_list_t* t_list = nullptr;
};
struct monomial_t {
    struct primary_t* primary = nullptr;
    int exponent = 1;
};;
struct term_t {
    int coefficient = 1;
    vector<struct monomial_t> monomials = {};
};
struct term_list_t {
    struct term_t term;
    Token op;
    struct term_list_t* next = nullptr;
};
struct stmt_t {
    StatementType stmt_type;
    int LHS = -1;
    struct poly_eval_t* pe = nullptr;
    int var = -1;
    struct stmt_t* next = nullptr;
};;

class Parser {
  public:
    struct stmt_t* ConsumeAllInput();
    int evaluate_term_list(map<string, int> local_symbol_table, struct term_list_t* term_list, vector<Token> id_list);
    int evaulate_poly(struct poly_eval_t* pe, int st_line_num);
    void execute_program(struct stmt_t* st);
    int get_poly_degree(struct term_list_t* term_list);

  private:
    LexicalAnalyzer lexer;
    void syntax_error();
    Token expect(TokenType expected_type);
    void semantic_error(SemanticErrorCode error_code, int line_num);
    void parse_tasks_section();
    void parse_tasks_num_list();
    void parse_poly_section();
    void parse_poly_decl_list();
    struct poly_decl_t parse_poly_decl();
    struct poly_header_t parse_poly_header();
    Token parse_poly_name();
    vector<Token> parse_id_list();
    struct term_list_t* parse_poly_body();
    struct term_list_t* parse_term_list();
    struct term_t parse_term();
    vector<struct monomial_t> parse_monomial_list();
    struct monomial_t parse_monomial();
    struct primary_t parse_primary();
    int parse_exponent();
    Token parse_add_operator();
    int parse_coefficient();
    struct stmt_t* parse_execute_section();
    struct stmt_t* parse_statement_list();
    struct stmt_t* parse_statement();
    struct stmt_t* parse_input_statement();
    struct stmt_t* parse_output_statement();
    struct stmt_t* parse_assign_statement();
    struct poly_eval_t parse_poly_evaluation();
    vector<struct poly_eval_arg_t> parse_argument_list();
    struct poly_eval_arg_t parse_argument();
    void parse_inputs_section();
    void parse_inputs_num_list();
};

#endif // __PARSER_H__
