#ifndef GALAGA_REPORT_DATA_H
#define GALAGA_REPORT_DATA_H
#include <stddef.h>
#define GALAGA_REPORT_BODY_CAP 7200
#define GALAGA_REPORT_TOKEN_CAP 257
extern const char *const galaga_report_categories[8];
int galaga_report_token(const char *token);
int galaga_report_body(char *out,size_t cap,const char *id,const char *version,
    unsigned category,unsigned stage,const char *title,const char *description);
int galaga_report_receipt(const char *json,const char *id,const char *sha256);
#endif
