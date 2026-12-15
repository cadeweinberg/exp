// Copyright (C) 2026 Cade Weinberg
//
// This file is part of exp.
//
// exp is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// exp is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with exp.  If not, see <http://www.gnu.org/licenses/>.


#ifndef EXP_SUPPORT_ERROR_H
#define EXP_SUPPORT_ERROR_H

#include <stdio.h>

#include "support/scalar.h"
#include "support/string_view.h"
#include "support/string.h"

#define INTERNAL_ERROR_BUFFER_SIZE 64

typedef struct _InternalError {
    int error_number;
    int line;
    char const *file;
    char buffer[INTERNAL_ERROR_BUFFER_SIZE];
} InternalError;

void internal_error_ctor(InternalError *error);
bool internal_error_set_message(InternalError *error, StringView message);

void internal_error_print(FILE *stream, InternalError *error);

#define INTERNAL_ERROR_STATIC_STACK_BUFFER_SIZE 4

typedef struct _InternalErrorStaticStack {
    i32 count;
    InternalError stack[INTERNAL_ERROR_STATIC_STACK_BUFFER_SIZE];
} InternalErrorStaticStack;

void internal_error_static_stack_init(InternalErrorStaticStack *stack);
inline i32 internal_error_static_stack_capacity([[maybe_unused]] InternalErrorStaticStack const *stack) {
    return INTERNAL_ERROR_STATIC_STACK_BUFFER_SIZE;
}
inline i32 internal_error_static_stack_count(InternalErrorStaticStack const *stack) {
    return stack->count;
}
inline bool internal_error_static_stack_is_empty(InternalErrorStaticStack const *stack) {
    return stack->count == 0;
}

/// returns true if push succeeds, false if stack is full
bool internal_error_static_stack_push(InternalErrorStaticStack *stack, InternalError *error);
InternalError *internal_error_static_stack_peek(InternalErrorStaticStack *stack);
void internal_error_static_stack_pop(InternalErrorStaticStack *stack);


typedef struct _InternalErrorDynamicStack {
    u64 count;
    u64 capacity;
    InternalError *stack;
} InternalErrorDynamicStack;

void internal_error_dynamic_stack_ctor(InternalErrorDynamicStack *stack);
void internal_error_dynamic_stack_dtor(InternalErrorDynamicStack *stack);

bool internal_error_dynamic_stack_push(InternalErrorDynamicStack *stack, InternalError *error);
InternalError *internal_error_dynamic_stack_peek(InternalErrorDynamicStack *stack);
void internal_error_dynamic_stack_pop(InternalErrorDynamicStack *stack);

inline u64 internal_error_dynamic_stack_count(InternalErrorDynamicStack const *stack) {
    return stack->count;
}
inline u64 internal_error_dynamic_stack_capacity(InternalErrorDynamicStack const *stack) {
    return stack->capacity;
}
inline bool internal_error_dynamic_stack_is_empty(InternalErrorDynamicStack const *stack) {
    return stack->count == 0;
}

typedef enum _UserErrorLevel : u8 {
    EXP_USER_ERROR_LEVEL_TRACE,
    EXP_USER_ERROR_LEVEL_INFO,
    EXP_USER_ERROR_LEVEL_WARNING,
    EXP_USER_ERROR_LEVEL_ERROR,
    EXP_USER_ERROR_LEVEL_FATAL,
} UserErrorLevel;

typedef enum _UserErrorRegion : u8 {
    EXP_USER_ERROR_REGION_NONE,
    EXP_USER_ERROR_REGION_LEXER,
    EXP_USER_ERROR_REGION_PARSER,
    EXP_USER_ERROR_REGION_ANALYSIS,
    EXP_USER_ERROR_REGION_OPTIMIZATION,
    EXP_USER_ERROR_REGION_CODEGEN,
} UserErrorRegion;

typedef u16 UserErrorCode;

typedef enum _UserErrorCodeLexer : UserErrorCode {
    EXP_USER_ERROR_CODE_LEXER_NONE,
    EXP_USER_ERROR_CODE_LEXER_UNEXPECTED_CHAR,
    //EXP_USER_ERROR_CODE_LEXER_UNMATCHED_SINGLE_QUOTE,
    EXP_USER_ERROR_CODE_LEXER_UNMATCHED_DOUBLE_QUOTE,
} UserErrorCodeLexer;

typedef enum _UserErrorCodeParser : UserErrorCode {
    EXP_USER_ERROR_CODE_PARSER_NONE,
    EXP_USER_ERROR_CODE_PARSER_INTEGER_LITERAL_OUT_OF_RANGE,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_END_COMMENT,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_BEGIN_BRACE,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_END_BRACE,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_BEGIN_PAREN,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_END_PAREN,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_BEIN_BRACKET,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_END_BRACKET,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_SEMICOLON,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_COLON,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_EQUAL,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_KEYWORD_CONST,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_KEYWORD_FN,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_EXPRESSION,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_STATEMENT,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_IDENTIFIER,
    EXP_USER_ERROR_CODE_PARSER_EXPECTED_TYPE,
    EXP_USER_ERROR_CODE_PARSER_UNEXPECTED_TOKEN,
} UserErrorCodeParser;

typedef enum _UserErrorCodeAnalysis : UserErrorCode {
    EXP_USER_ERROR_CODE_ANALYSIS_UNDEFINED_SYMBOL,
    EXP_USER_ERROR_CODE_ANALYSIS_TYPE_MISMATCH,
} UserErrorCodeAnalysis;

typedef struct _UserError {
    UserErrorLevel  level;
    UserErrorRegion region;
    UserErrorCode   code;
    int line;
    char const *file;
    String message;
} UserError;

void user_error_ctor(UserError *error);
void user_error_dtor(UserError *error);

void user_error_print(FILE *stream, UserError *error);

typedef struct _UserErrorStack {
    u64 count;
    u64 capacity;
    UserError *buffer;
} UserErrorStack;

void user_error_stack_ctor(UserErrorStack *stack);
void user_error_stack_dtor(UserErrorStack *stack);

bool user_error_stack_push(UserErrorStack *stack, UserError *error);
UserError *user_error_stack_peek(UserErrorStack *stack);
void user_error_stack_pop(UserErrorStack *stack);

inline u64 user_error_stack_count(UserErrorStack const *stack) {
    return stack->count;
}
inline u64 user_error_stack_capacity(UserErrorStack const *stack) {
    return stack->capacity;
}
inline bool user_error_stack_is_empty(UserErrorStack const *stack) {
    return stack->count == 0;
}

typedef struct _ErrorContext {
    InternalErrorStaticStack internal_error_static_stack;
    InternalErrorDynamicStack internal_error_dynamic_stack;
    UserErrorStack user_error_stack;
} ErrorContext;

void error_context_ctor(ErrorContext *context);
void error_context_dtor(ErrorContext *context);

bool error_context_internal_error_static_push(ErrorContext *context, InternalError *error);
InternalError *error_context_internal_error_static_peek(ErrorContext *context);
void error_context_internal_error_static_pop(ErrorContext *context);

bool error_context_internal_error_dynamic_push(ErrorContext *context, InternalError *error);
InternalError *error_context_internal_error_dynamic_peek(ErrorContext *context);
void error_context_internal_error_dynamic_pop(ErrorContext *context);

bool error_context_user_error_push(ErrorContext *context, UserError *error);
UserError *error_context_user_error_peek(ErrorContext *context);
void error_context_user_error_pop(ErrorContext *context);

#endif // !EXP_SUPPORT_ERROR_H
