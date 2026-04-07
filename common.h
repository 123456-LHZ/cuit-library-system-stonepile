#pragma once

int common_confirm_yes_no(const char *prompt);
int input_int(const char *prompt,int min,int max,const char *error_msg);
int input_string(const char *prompt,char *buffer,int size,const char *error_msg);
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg);