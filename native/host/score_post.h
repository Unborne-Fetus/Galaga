#ifndef GALAGA_SCORE_POST_H
#define GALAGA_SCORE_POST_H
#include "galaga_scores.h"
int galaga_score_uuid(char out[37]);
/* 1=confirmed, -1=permanent rejection, 0=retry after transport/server failure. */
int galaga_score_post(const char *json);
#endif
