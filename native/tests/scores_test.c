#include "galaga_scores.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)) {fprintf(stderr,"scores failure on line %u\n",__LINE__);return 1;} } while(0)

int main(void) {
    GalagaScore board[GALAGA_TOP_COUNT]={{0}},restored[GALAGA_TOP_COUNT]={{0}};
    CHECK(!galaga_scores_insert(board,0,"BAD"));
    CHECK(!galaga_scores_insert(board,1000000,"BAD"));
    CHECK(!galaga_scores_insert(board,20,"!??"));
    CHECK(galaga_scores_insert(board,6000,"DOT"));
    CHECK(galaga_scores_insert(board,8000,"GAL"));
    CHECK(galaga_scores_insert(board,3300,"AAA"));
    CHECK(galaga_scores_insert(board,6000,"TIE"));
    CHECK(galaga_scores_insert(board,13500,"TOP"));
    CHECK(!galaga_scores_insert(board,2300,"LOW"));
    CHECK(!galaga_scores_insert(board,3300,"TIE"));
    CHECK(!strcmp(board[0].initials,"TOP") && board[0].points==13500);
    CHECK(!strcmp(board[2].initials,"DOT") && !strcmp(board[3].initials,"TIE"));
    CHECK(galaga_scores_insert(board,5200,"FIT") && board[4].points==5200);
    char encoded[GALAGA_BOARD_RECORD_CAP];
    CHECK(!galaga_scores_format(encoded,12,board));
    CHECK(galaga_scores_format(encoded,sizeof encoded,board));
    CHECK(galaga_scores_parse(encoded,restored));
    for(unsigned i=0;i<GALAGA_TOP_COUNT;++i)
        CHECK(restored[i].points==board[i].points && !strcmp(restored[i].initials,board[i].initials));
    encoded[20]='x';
    CHECK(!galaga_scores_parse(encoded,restored));
    CHECK(restored[0].points==13500);
    puts("LOCAL TOP FIVE PASS: sorted rank, ties, score limits and malformed-storage isolation");
    return 0;
}
