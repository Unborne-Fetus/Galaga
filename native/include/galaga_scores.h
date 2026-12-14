#ifndef GALAGA_SCORES_H
#define GALAGA_SCORES_H
#include <stddef.h>
enum { GALAGA_TOP_COUNT=5, GALAGA_BOARD_RECORD_CAP=96 };
typedef struct { unsigned points; char initials[4]; } GalagaScore;
int galaga_scores_format(char *text,size_t cap,const GalagaScore scores[GALAGA_TOP_COUNT]);
int galaga_scores_parse(const char *text,GalagaScore scores[GALAGA_TOP_COUNT]);
unsigned galaga_scores_rank(const GalagaScore scores[GALAGA_TOP_COUNT],unsigned points);
int galaga_scores_insert(GalagaScore scores[GALAGA_TOP_COUNT],unsigned points,const char initials[4]);
#endif
