/*
 * Copyright (C) Rida Bazzi, 2020
 *
 * Do not share this file with anyone
 *
 * Do not post this file or derivatives of
 * of this file online
 *
 */
#include <iostream>
#include <cstdlib>
#include <map>
#include <cmath>
#include <algorithm>
#include "parser.h"

using namespace std;

map<string, int> global_symbol_table;
vector<int> global_memory(MEMORY_BLOCK_SIZE, 0);
int global_available_index = 0;
int stmt_line_num = 0;

vector<int> tasks = {};
vector<poly_decl_t> polynomials = {};
vector<int> inputs = {};
vector<int> outputs = {};

vector<int> unintialized_vars = {};
vector<Token> useless_vars = {};
vector<Token> assigned_vars_temp = {};
vector<int> semantic_error_lines = {};
SemanticErrorCode semantic_error_code = NO_ERROR;
int syntax_error_count = 0;

void Parser::syntax_error() {
    if (find(tasks.begin(), tasks.end(), 1) != tasks.end()) {
        cout << "SYNTAX ERROR !!!!!&%!!\n";
        exit(0);
    }
    syntax_error_count++;
}

Token Parser::expect(TokenType expected_type) {
    Token t = lexer.GetToken();
    if (t.token_type != expected_type)
        syntax_error();
    return t;
}

void Parser::semantic_error(SemanticErrorCode error_code, int line_num) {
    semantic_error_code = error_code;
    semantic_error_lines.push_back(line_num);
}

struct stmt_t* Parser::ConsumeAllInput() {
    parse_tasks_section();
    parse_poly_section();
    struct stmt_t* stmts = parse_execute_section();
    parse_inputs_section();
    return stmts;
}

void Parser::parse_tasks_section() {
    expect(TASKS);
    parse_tasks_num_list();
}

void Parser::parse_tasks_num_list() {
    Token num = expect(NUM);
    tasks.push_back(atoi(num.lexeme.c_str()));
    Token t = lexer.peek(1);
    if (t.token_type == NUM) {
        parse_tasks_num_list();
    } else if (t.token_type != POLY) {
        syntax_error();
    }
}

void Parser::parse_poly_section() {
    expect(POLY);
    parse_poly_decl_list();
}

void Parser::parse_poly_decl_list() {
    struct poly_decl_t poly_decl = parse_poly_decl();
    Token t = lexer.peek(1);
    if (t.token_type == ID) {
        parse_poly_decl_list();
    } else if (t.token_type != EXECUTE) {
        syntax_error();
    }
}

struct poly_decl_t Parser::parse_poly_decl() {
    struct poly_decl_t poly_decl;
    poly_decl.header = parse_poly_header();
    for (auto poly : polynomials) {
        if (poly.header.name.lexeme == poly_decl.header.name.lexeme) {
            semantic_error(DUPLICATE_POLY, poly_decl.header.name.line_no);
            break;
        }
    }
    polynomials.push_back(poly_decl);
    expect(EQUAL);
    poly_decl.body = parse_poly_body();
    polynomials[polynomials.size()-1] = poly_decl;
    expect(SEMICOLON);
    return poly_decl;
}

struct poly_header_t Parser::parse_poly_header() {
    struct poly_header_t header;
    header.name = parse_poly_name();
    Token t = lexer.peek(1);
    if (t.token_type == LPAREN) {
        expect(LPAREN);
        header.id_list = parse_id_list();
        expect(RPAREN);
    } else if (t.token_type == EQUAL) {
        Token x_token;
        x_token.token_type = ID;
        x_token.lexeme = "x";
        x_token.line_no = header.name.line_no;
        header.id_list = { x_token };
    } else {
        syntax_error();
    }
    return header;
}

Token Parser::parse_poly_name() {
    return expect(ID);
}

vector<Token> Parser::parse_id_list() {
    vector<Token> ids;
    ids.push_back(expect(ID));
    Token t = lexer.peek(1);
    if (t.token_type == COMMA) {
        expect(COMMA);
        vector<Token> more_ids = parse_id_list();
        ids.insert(ids.end(), more_ids.begin(), more_ids.end());
    } else if (t.token_type != RPAREN) {
        syntax_error();
    }
    return ids;
}

struct term_list_t* Parser::parse_poly_body() {
    return parse_term_list();
}

struct term_list_t* Parser::parse_term_list() {
    struct term_list_t* tl = new term_list_t;
    tl->term = parse_term();
    Token t = lexer.peek(1);
    if (t.token_type == PLUS || t.token_type == MINUS) {
        tl->op = parse_add_operator();
        tl->next = parse_term_list();
    }
    return tl;
}

struct term_t Parser::parse_term() {
    struct term_t term;
    Token t = lexer.peek(1);
    if (t.token_type == NUM) {
        term.coefficient = parse_coefficient();
        Token t2 = lexer.peek(1);
        if (t2.token_type == ID || t2.token_type == LPAREN) {
            term.monomials = parse_monomial_list();
        }
    } else if (t.token_type == ID || t.token_type == LPAREN) {
        term.monomials = parse_monomial_list();
    } else {
        syntax_error();
    }
    return term;
}

vector<struct monomial_t> Parser::parse_monomial_list() {
    vector<struct monomial_t> monomials;
    monomials.push_back(parse_monomial());
    Token t = lexer.peek(1);
    if (t.token_type == ID || t.token_type == LPAREN) {
        vector<struct monomial_t> more_monomials = parse_monomial_list();
        monomials.insert(monomials.end(), more_monomials.begin(), more_monomials.end());
    }
    return monomials;
}

struct monomial_t Parser::parse_monomial() {
    struct monomial_t monomial;
    monomial.primary = new primary_t(parse_primary());
    Token t = lexer.peek(1);
    if (t.token_type == POWER) {
        monomial.exponent = parse_exponent();
    }
    return monomial;
}

struct primary_t Parser::parse_primary() {
    struct primary_t primary;
    Token t = lexer.peek(1);
    if (t.token_type == ID) {
        primary.kind = VAR;
        Token id = expect(ID);
        for (int i=0; i<polynomials.back().header.id_list.size(); i++) {
            Token temp = polynomials.back().header.id_list[i];
            if (temp.lexeme == id.lexeme) {
                primary.var = i;
                break;
            }
        }
        if (primary.var == -1) {
            semantic_error(INVALID_MONO, id.line_no);
        }
    } else if (t.token_type == LPAREN) {
        primary.kind = TERM_LIST;
        expect(LPAREN);
        primary.t_list = parse_term_list();
        expect(RPAREN);
    } else {
        syntax_error();
    }
    return primary;
}

int Parser::parse_exponent() {
    expect(POWER);
    Token t = expect(NUM);
    return atoi(t.lexeme.c_str());
}

Token Parser::parse_add_operator() {
    Token t = lexer.peek(1);
    if (t.token_type == PLUS) {
        return expect(PLUS);
    } else if (t.token_type == MINUS) {
        return expect(MINUS);
    } else {
        syntax_error();
        t.token_type = PLUS;
        return t;
    }
}

int Parser::parse_coefficient() {
    Token t = expect(NUM);
    return atoi(t.lexeme.c_str());
}

struct stmt_t* Parser::parse_execute_section() {
    Token t = expect(EXECUTE);
    stmt_line_num = t.line_no+1;
    return parse_statement_list();
}

struct stmt_t* Parser::parse_statement_list() {
    struct stmt_t* st = parse_statement();
    Token t = lexer.peek(1);
    if (t.token_type == INPUT || t.token_type == OUTPUT || t.token_type == ID) {   
        if (st == nullptr) {
            return nullptr;
        }
        st->next = parse_statement_list();
    } else if (t.token_type != INPUTS) {
        syntax_error();
    }
    return st;
}

struct stmt_t* Parser::parse_statement() {
    Token t = lexer.peek(1);
    if (t.token_type == INPUT) {
        return parse_input_statement();
    } else if (t.token_type == OUTPUT) {
        return parse_output_statement();
    } else if (t.token_type == ID) {
        return parse_assign_statement();
    } else {
        syntax_error();
        return nullptr;
    }
}

struct stmt_t* Parser::parse_input_statement() {
    struct stmt_t* st = new stmt_t;
    expect(INPUT);
    st->stmt_type = INPUT_TYPE;
    Token t = expect(ID);
    if (global_symbol_table.find(t.lexeme) == global_symbol_table.end()) {
        global_symbol_table[t.lexeme] = global_available_index++;
        if (global_available_index == global_memory.size()) {
            global_memory.resize(global_memory.size() + MEMORY_BLOCK_SIZE, 0);
        }
    }
    st->var = global_symbol_table[t.lexeme];
    int assigned_var_index = -1;
    for (int i=0; i<assigned_vars_temp.size(); i++) {
        if (assigned_vars_temp[i].lexeme == t.lexeme) {
            assigned_var_index = i;
            break;
        }
    }
    if (assigned_var_index != -1) {
        useless_vars.push_back(assigned_vars_temp[assigned_var_index]);
        assigned_vars_temp.erase(assigned_vars_temp.begin()+assigned_var_index);
    }
    expect(SEMICOLON);
    return st;
}

struct stmt_t* Parser::parse_output_statement() {
    struct stmt_t* st = new stmt_t;
    expect(OUTPUT);
    st->stmt_type = OUTPUT_TYPE;
    Token t = expect(ID);
    if (global_symbol_table.find(t.lexeme) == global_symbol_table.end()) {
        unintialized_vars.push_back(t.line_no);
    } else {
        st->var = global_symbol_table[t.lexeme];
    }
    int assigned_var_index = -1;
    for (int i=0; i<assigned_vars_temp.size(); i++) {
        if (assigned_vars_temp[i].lexeme == t.lexeme) {
            assigned_var_index = i;
            break;
        }
    }
    if (assigned_var_index != -1) {
        assigned_vars_temp.erase(assigned_vars_temp.begin()+assigned_var_index);
    }
    expect(SEMICOLON);
    return st;
}

struct stmt_t* Parser::parse_assign_statement() {
    struct stmt_t* st = new stmt_t;
    st->stmt_type = ASSIGN_TYPE;
    Token t = expect(ID);
    expect(EQUAL);
    st->pe = new poly_eval_t(parse_poly_evaluation());
    expect(SEMICOLON);
    if (global_symbol_table.find(t.lexeme) == global_symbol_table.end()) {
        global_symbol_table[t.lexeme] = global_available_index++;
        if (global_available_index == global_memory.size()) {
            global_memory.resize(global_memory.size() + MEMORY_BLOCK_SIZE, 0);
        }
    }
    st->LHS = global_symbol_table[t.lexeme];
    int assigned_var_index = -1;
    for (int i=0; i<assigned_vars_temp.size(); i++) {
        if (assigned_vars_temp[i].lexeme == t.lexeme) {
            assigned_var_index = i;
            break;
        }
    }
    if (assigned_var_index != -1) {
        useless_vars.push_back(assigned_vars_temp[assigned_var_index]);
        assigned_vars_temp.erase(assigned_vars_temp.begin()+assigned_var_index);
    }
    assigned_vars_temp.push_back(t);
    return st;
}

struct poly_eval_t Parser::parse_poly_evaluation() {
    struct poly_eval_t pe;
    Token poly_name = parse_poly_name();
    pe.index = -1;
    for (int i=0; i<polynomials.size(); i++) {
        if (polynomials[i].header.name.lexeme == poly_name.lexeme) {
            pe.index = i;
            break;
        }
    }
    if (pe.index == -1) {
        semantic_error(UNDECLARED_POLY, poly_name.line_no);
    }
    expect(LPAREN);
    pe.arguments = parse_argument_list();
    expect(RPAREN);
    for (auto poly: polynomials) {
        if (poly.header.name.lexeme == poly_name.lexeme) {
            if (pe.arguments.size() != poly.header.id_list.size()) {
                semantic_error(WRONG_NUM_ARGS, poly_name.line_no);
            }
            break;
        }
    }
    return pe;
}

vector<struct poly_eval_arg_t> Parser::parse_argument_list() {
    vector<struct poly_eval_arg_t> arguments;
    arguments.push_back(parse_argument());
    Token t = lexer.peek(1);
    if (t.token_type == COMMA) {
        expect(COMMA);
        vector<struct poly_eval_arg_t> more_arguments = parse_argument_list();
        arguments.insert(arguments.end(), more_arguments.begin(), more_arguments.end());
    } else if (t.token_type != RPAREN) {
        syntax_error();
    }
    return arguments;
}

struct poly_eval_arg_t Parser::parse_argument() {
    struct poly_eval_arg_t argument;
    Token t1 = lexer.peek(1);
    Token t2 = lexer.peek(2);
    if (t1.token_type == ID) {
        if (t2.token_type == LPAREN) {
            argument.kind = POLYEVALARG;
            argument.pe = new poly_eval_t(parse_poly_evaluation());
        } else {
            argument.kind = IDARG;
            Token id = expect(ID);
            if (global_symbol_table.find(id.lexeme) == global_symbol_table.end()) {
                unintialized_vars.push_back(id.line_no);
            } else {
                argument.index = global_symbol_table[id.lexeme];
            }
            int assigned_var_index = -1;
            for (int i=0; i<assigned_vars_temp.size(); i++) {
                if (assigned_vars_temp[i].lexeme == id.lexeme) {
                    assigned_var_index = i;
                    break;
                }
            }
            if (assigned_var_index != -1) {
                assigned_vars_temp.erase(assigned_vars_temp.begin()+assigned_var_index);
            }
        }
    } else if (t1.token_type == NUM) {
        argument.kind = NUMARG;
        Token num = expect(NUM);
        argument.value = atoi(num.lexeme.c_str());
    } else {
        syntax_error();
    }
    return argument;
}

void Parser::parse_inputs_section() {
    expect(INPUTS);
    parse_inputs_num_list();
}

void Parser::parse_inputs_num_list() {
    Token num = expect(NUM);
    inputs.push_back(atoi(num.lexeme.c_str()));
    Token t = lexer.peek(1);
    if (t.token_type == NUM) {
        parse_inputs_num_list();
    } else if (t.token_type != END_OF_FILE) {
        syntax_error();
    }
}

int Parser::evaluate_term_list(map<string, int> local_symbol_table, struct term_list_t* tl, vector<Token> id_list) {
    if (tl==nullptr) {
        return 0;
    }
    int term_val = tl->term.coefficient;
    for (int i=0; i<tl->term.monomials.size(); i++) {
        struct monomial_t monomial = tl->term.monomials[i];
        int primary_val = 0;
        if (monomial.primary->kind == VAR) {
            if (monomial.primary->var >= id_list.size() || monomial.primary->var == -1 || local_symbol_table.find(id_list[monomial.primary->var].lexeme) == local_symbol_table.end()) {
                primary_val = 0;
            } else {
                primary_val = local_symbol_table[id_list[monomial.primary->var].lexeme];
            }
        } else if (monomial.primary->kind == TERM_LIST) {
            primary_val = evaluate_term_list(local_symbol_table, monomial.primary->t_list, id_list);
        }
        term_val *= pow(primary_val, monomial.exponent);
    }
    if (tl->op.token_type == PLUS) {
        return term_val + evaluate_term_list(local_symbol_table, tl->next, id_list);
    } else if (tl->op.token_type == MINUS) {
        return term_val - evaluate_term_list(local_symbol_table, tl->next, id_list);
    }
    return term_val;
}

int Parser::evaulate_poly(struct poly_eval_t* pe, int st_line_num) {
    int result = 0;
    map<string, int> local_symbol_table = {};
    if (pe == nullptr || pe->index == -1) {
        return 0;
    }
    struct term_list_t* tl = polynomials[pe->index].body;
    if (pe->arguments.size() != polynomials[pe->index].header.id_list.size()) {
        semantic_error(WRONG_NUM_ARGS, st_line_num);
    }
    vector<Token> id_list = polynomials[pe->index].header.id_list;
    for (int i=0; i<id_list.size(); i++) {
        if (pe->arguments[i].kind == POLYEVALARG) {
            local_symbol_table[id_list[i].lexeme] = evaulate_poly(pe->arguments[i].pe, st_line_num);
        } else if (pe->arguments[i].kind == IDARG) {
            if (i >= pe->arguments.size() || pe->arguments[i].index == -1) {
                local_symbol_table[id_list[i].lexeme] = 0;
            } else {
                local_symbol_table[id_list[i].lexeme] = global_memory[pe->arguments[i].index];
            }
        } else if (pe->arguments[i].kind == NUMARG) {
            if (i >= pe->arguments.size()) {
                local_symbol_table[id_list[i].lexeme] = 0;
            } else {
                local_symbol_table[id_list[i].lexeme] = pe->arguments[i].value;
            }
        }
    }
    return evaluate_term_list(local_symbol_table, tl, id_list);
}

void Parser::execute_program(struct stmt_t* st) {
    int input_index = 0;
    while (st != nullptr) {
        if (st->stmt_type == INPUT_TYPE) {
            if (st->var != -1) {
                global_memory[st->var] = inputs.at(input_index);
                input_index++;
            }
        } else if (st->stmt_type == OUTPUT_TYPE) {
            if (st->var != -1) {
                outputs.push_back(global_memory[st->var]);
            }
        } else if (st->stmt_type == ASSIGN_TYPE) {
            if (st->LHS != -1) {
                global_memory[st->LHS] = evaulate_poly(st->pe, stmt_line_num);
            }
        }
        st = st->next;
        stmt_line_num++;
    }
}

int Parser::get_poly_degree(struct term_list_t* tl) {
    int max_deg = 0;
    while (tl != nullptr) {
        int term_deg = 0;
        if (tl->term.monomials.size() != 0) {
            for (auto monomial : tl->term.monomials) {
                int primary_deg = 0;
                if (monomial.primary->kind == VAR) {
                    primary_deg = 1;
                } else if (monomial.primary->kind == TERM_LIST) {
                    primary_deg = get_poly_degree(monomial.primary->t_list);
                }
                term_deg += (primary_deg * monomial.exponent);
            }
        }
        if (term_deg > max_deg) {
            max_deg = term_deg;
        }
        tl = tl->next;
    }
    return max_deg;
}

int main() {
    Parser parser;
    struct stmt_t* stmts = parser.ConsumeAllInput();
    if (!(find(tasks.begin(), tasks.end(), 1) != tasks.end() && semantic_error_code != NO_ERROR && syntax_error_count == 0)) {
        parser.execute_program(stmts);
    }
    sort(tasks.begin(), tasks.end());
    tasks.erase(unique(tasks.begin(), tasks.end()), tasks.end());
    for (auto task: tasks) {
        if (task == 1) {
            if (semantic_error_code != NO_ERROR) {
                sort(semantic_error_lines.begin(), semantic_error_lines.end());
                cout << "Semantic Error Code " << semantic_error_code << ":";
                for (int line_num : semantic_error_lines) {
                    cout << " " << line_num;
                }
                cout << endl;
                exit(0);
            }
        } else if (task == 2) {
            if (syntax_error_count>0 || semantic_error_code!=NO_ERROR) {
                exit(0);
            }
            for (auto output : outputs) {
                cout << output << endl;
            }
        } else if (task == 3) {
            if (syntax_error_count>0 || semantic_error_code!=NO_ERROR) {
                exit(0);
            }
            if (unintialized_vars.size() == 0) {
                continue;
            }
            cout << "Warning Code 1:";
            sort(unintialized_vars.begin(), unintialized_vars.end());
            for (int line_num : unintialized_vars) {
                cout << " " << line_num;
            }
            cout << endl;
        } else if (task == 4) {
            if (syntax_error_count>0 || semantic_error_code!=NO_ERROR) {
                exit(0);
            }
            useless_vars.insert(useless_vars.end(), assigned_vars_temp.begin(), assigned_vars_temp.end());
            if (useless_vars.size() == 0) {
                continue;
            }
            cout << "Warning Code 2:";
            sort(useless_vars.begin(), useless_vars.end(), [](Token a, Token b) { return a.line_no < b.line_no; });
            for (auto useless : useless_vars) {
                cout << " " << useless.line_no;
            }
            cout << endl;
        } else if (task == 5) {
            if (syntax_error_count>0 || semantic_error_code!=NO_ERROR) {
                exit(0);
            }
            for (auto poly : polynomials) {
                cout << poly.header.name.lexeme << ": " << parser.get_poly_degree(poly.body) << endl;
            }
        }
    }
    return 0;
}
