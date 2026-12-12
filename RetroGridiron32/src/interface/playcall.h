// Play-calling screen (drawn over the live 3D field): formation tabs, play
// list and a diagram of the selected play. Receivers in the diagram carry the
// same coloured 1-5 key icons the passing controls use. Also used at the line
// for audibles, and for kickoff / PAT choices.
#pragma once
#include "../gameplay/match.h"
#include "ui.h"

struct PlayCallUI {
    enum Mode { M_PLAYS, M_KICKOFF, M_PAT };
    int side;                    // 0 offense, 1 defense
    int mode;
    bool audible;
    int form;                    // formation tab; offense has an extra SPECIAL tab
    int plays[48];
    int n;
    ui::List list;
    bool flip;
    bool two_point;              // PAT: picking a two-point play
    int rec_numbering;

    void open(const Match& m, int side, bool audible, int rec_numbering);
    // Returns 1 when a call was made (submitted or audibled), -1 when an
    // audible was cancelled, 0 while open.
    int update(Match& m);
    void draw(const Match& m);

  private:
    void load_form();
    int nforms() const;
    bool special_tab() const;
    void draw_offense_diagram(int play, int x, int y, int w, int h);
    void draw_defense_diagram(int play, int x, int y, int w, int h);
};
