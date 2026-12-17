#ifndef CRONOTOOLS_CONTENT_H
#define CRONOTOOLS_CONTENT_H

/* Blocchi di testo delle pagine del sito. Il grassetto è racchiuso fra \001 e \002;
   nelle versioni \037 separa il nome dalla data. */
typedef enum { CT_TITLE, CT_LEAD, CT_KICKER, CT_H2, CT_H3, CT_P, CT_LI, CT_Q, CT_A, CT_VERSION } CtBlockType;

typedef struct {
    CtBlockType type;
    const char *text;
} CtBlock;

extern const CtBlock ct_info_blocks[];
extern const int ct_info_count;
extern const CtBlock ct_info_mobile_blocks[];   /* release_notes.c */
extern const int ct_info_mobile_count;
extern const CtBlock ct_terms_blocks[];
extern const int ct_terms_count;
extern const CtBlock ct_faq_blocks[];
extern const int ct_faq_count;
extern const CtBlock ct_guide_blocks[];
extern const int ct_guide_count;

typedef struct { const char *id, *name, *icon; unsigned color; } CtGroupMeta;
typedef struct { int group; const char *name, *description; int first, count; } CtFamilyMeta;
typedef struct { const char *id, *name, *description, *sample; } CtToolMeta;

#define CT_GROUPS 10
#define CT_FAMILIES 23
#define CT_TOOLS 100
extern const CtGroupMeta ct_groups[CT_GROUPS];
extern const CtFamilyMeta ct_families[CT_FAMILIES];
extern const CtToolMeta ct_tools[CT_TOOLS];

#endif
