#ifndef CRONOTOOLS_UTILITIES_H
#define CRONOTOOLS_UTILITIES_H

#include <stddef.h>

#ifdef __ANDROID__
#include <jni.h>
#endif

typedef struct {
    int category;
    int family;
    const char *name;
} CtTool;

typedef struct {
    int category;
    const char *name;
} CtFamily;

int ct_category_count(void);
const char *ct_category_name(int category);
int ct_family_count(int category);
const CtFamily *ct_family_at(int category, int index);
int ct_tool_count(int category, int family);
const CtTool *ct_tool_at(int category, int family, int index);
int ct_execute(int category, int family, int variant, const char *input, char *output, size_t output_size);
const char *ct_guide_text(void);
const char *ct_terms_text(void);
#ifdef __ANDROID__
void ct_set_java_vm(JavaVM *vm);
#endif

#endif
