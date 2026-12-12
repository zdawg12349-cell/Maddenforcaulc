#include "roster.h"
#include "teams.h"

const char* const g_first_names[] = {
    "AARON", "ADRIAN", "AJ", "ALEX", "ANDRE", "ANTHONY", "AUSTIN", "BEN", "BLAKE", "BRANDON", "BRETT", "BRIAN",
    "BRYCE", "CALEB", "CALVIN", "CAMERON", "CARL", "CARSON", "CHASE", "CHRIS", "CLAY", "COLE", "COLTON", "CONNOR",
    "COREY", "CURTIS", "DAMON", "DANIEL", "DANTE", "DARIUS", "DARNELL", "DAVID", "DEAN", "DEREK", "DESMOND", "DEVIN",
    "DOMINIC", "DONOVAN", "DREW", "DWAYNE", "DYLAN", "ELI", "ELIJAH", "EMMETT", "ERIC", "ETHAN", "EVAN", "FRANK",
    "GABE", "GARRETT", "GRANT", "GREG", "HAYDEN", "HECTOR", "HUNTER", "ISAAC", "ISAIAH", "JACE", "JACK", "JALEN",
    "JAMAL", "JAMES", "JARED", "JASON", "JAVON", "JAY", "JEROME", "JESSE", "JOEL", "JORDAN", "JOSH", "JULIAN",
    "JUSTIN", "KEITH", "KENNY", "KEVIN", "KYLE", "LAMAR", "LANCE", "LEON", "LOGAN", "LUCAS", "LUKE", "MALIK",
    "MARCUS", "MARIO", "MARK", "MASON", "MATT", "MAX", "MICAH", "MILES", "MITCH", "NATE", "NICK", "NOAH",
    "OMAR", "OSCAR", "OWEN", "PARKER", "PAUL", "PERCY", "QUINN", "RAY", "REGGIE", "RICO", "RILEY", "ROB",
    "ROMAN", "RYAN", "SAM", "SEAN", "SETH", "SHANE", "SPENCER", "TANNER", "TERRELL", "TOBY", "TONY", "TRAVIS",
    "TREY", "TROY", "TYLER", "TYRONE", "VICTOR", "WADE", "WESLEY", "XAVIER", "ZACH", "ZEKE",
};
const char* const g_last_names[] = {
    "ABBOTT", "ACKERMAN", "ALDRIDGE", "ARCHER", "ATWATER", "BAILEY", "BANKS", "BARLOW", "BAXTER", "BECKETT", "BELL",
    "BENSON", "BISHOP", "BLAKELY", "BOONE", "BOWMAN", "BRADDOCK", "BRANNON", "BRIGGS", "BROOKS", "BURKE", "CALDWELL",
    "CANNON", "CARVER", "CHAMBERS", "CLAYTON", "COLLIER", "CONLEY", "CROSBY", "CRUZ", "DALTON", "DAWSON", "DECKER",
    "DELANEY", "DILLARD", "DIXON", "DORSEY", "DRAKE", "DUNCAN", "EASTON", "ELLIS", "EMERSON", "FARLEY", "FENWICK",
    "FIELDS", "FLETCHER", "FORD", "FOSTER", "FRANKLIN", "GAINES", "GARNER", "GIBBS", "GRAVES", "GRAYSON", "GRIFFIN",
    "HALE", "HAMMOND", "HARDY", "HARPER", "HAWKINS", "HAYES", "HOLLAND", "HOLT", "HOPKINS", "HUDSON", "INGRAM",
    "IRVING", "JACKSON", "JENNINGS", "JETER", "KEMP", "KENDRICK", "KINCAID", "KNOX", "LANCASTER", "LANE", "LAWSON",
    "LIVINGSTON", "LOCKHART", "LYONS", "MADDOX", "MALONE", "MANNING", "MARSH", "MAXWELL", "MCCALL", "MERCER",
    "MILLS", "MONROE", "MORENO", "MURPHY", "NASH", "NEWTON", "NORRIS", "OAKLEY", "OLIVER", "OSBORNE", "PACE",
    "PARRISH", "PAYTON", "PEARSON", "PHELPS", "PIERCE", "PORTER", "PRESTON", "PRICE", "QUINLAN", "RAMSEY", "RANDALL",
    "REED", "REYES", "RHODES", "RICHMOND", "RIDLEY", "ROWE", "RUSSO", "SALAZAR", "SAWYER", "SHAW", "SIMMS", "SLATER",
    "SPARKS", "STANTON", "STEELE", "STONE", "SULLIVAN", "SUTTON", "TATE", "THORNE", "TILLMAN", "TOWNSEND", "TUCKER",
    "VANCE", "VAUGHN", "WALKER", "WALLACE", "WARD", "WATKINS", "WEBB", "WELLS", "WHITFIELD", "WILKES", "WINSLOW",
    "WOODARD", "WYATT", "YATES", "YORK", "YOUNG", "ZIMMER", "BRISCOE", "CARTWRIGHT", "DEVEREAUX", "ESPINOZA",
    "FAIRBANKS", "GALLOWAY", "HOLLOWAY", "KILGORE", "LANDRY", "MCKINNEY", "OKAFOR", "PEMBERTON", "RAWLINGS",
    "SHEPPARD", "THIBODEAUX", "UNDERWOOD", "VALENTINE", "WHITAKER", "ALVAREZ", "BOATENG", "CASTILLO", "DUBOIS",
    "EZEKIEL", "FAULKNER", "GUERRERO", "HENDRICKS", "IWUCHUKWU", "JOHANSSON", "KOWALSKI", "LINDQVIST", "MBEKI",
    "NAKAMURA", "OYELARAN", "PETROV", "ROUSSEAU", "SANTANA", "TAUFA", "UCHE", "VILLANUEVA", "WOJCIK",
};
int num_first_names() { return (int)(sizeof(g_first_names) / sizeof(g_first_names[0])); }
int num_last_names() { return (int)(sizeof(g_last_names) / sizeof(g_last_names[0])); }

const char* pos_name(int pos) {
    static const char* n[P_COUNT] = {"QB", "HB", "FB", "WR", "TE", "LT", "LG", "C", "RG", "RT",
                                     "DE", "DT", "OLB", "MLB", "CB", "FS", "SS", "K", "P"};
    return (pos >= 0 && pos < P_COUNT) ? n[pos] : "--";
}
const char* attr_name(int a) {
    static const char* n[AT_COUNT] = {"SPD", "ACC", "STR", "AGI", "STA", "AWR", "THP", "SAC", "MAC", "DAC", "TOR", "PMO",
                                      "CAR", "BCV", "TRK", "SFA", "JUK", "SPN", "ELU", "CTH", "CIT", "RTE", "REL", "JMP",
                                      "SPC", "PBK", "RBK", "TEC", "TAK", "PUR", "POW", "BSH", "MCV", "ZCV", "KPW", "KAC", "CON"};
    return (a >= 0 && a < AT_COUNT) ? n[a] : "--";
}
const char* player_first(const Player& p) { return g_first_names[p.first % num_first_names()]; }
const char* player_last(const Player& p) { return g_last_names[p.last % num_last_names()]; }
void player_name(const Player& p, char* out, size_t n) { snprintf(out, n, "%c. %s", player_first(p)[0], player_last(p)); }

bool pos_is_ol(int p) { return p >= P_LT && p <= P_RT; }
bool pos_is_dl(int p) { return p == P_DE || p == P_DT; }
bool pos_is_lb(int p) { return p == P_OLB || p == P_MLB; }
bool pos_is_db(int p) { return p == P_CB || p == P_FS || p == P_SS; }
int pos_group(int p) {
    if (p == P_QB) return 0;
    if (p == P_HB || p == P_FB) return 1;
    if (p == P_WR) return 2;
    if (p == P_TE) return 3;
    if (pos_is_ol(p)) return 4;
    if (pos_is_dl(p)) return 5;
    if (pos_is_lb(p)) return 6;
    if (pos_is_db(p)) return 7;
    return 8;
}

// ---------------------------------------------------------------------------
// Overall rating weights (percent) per position
struct W { uint8_t a, w; };
#define WEND {255, 0}
static const W W_QB[] = {{AT_THP, 18}, {AT_SAC, 14}, {AT_MAC, 14}, {AT_DAC, 10}, {AT_AWR, 16}, {AT_TOR, 9}, {AT_PMO, 8}, {AT_SPD, 4}, {AT_AGI, 4}, {AT_BAL, 3}, WEND};
static const W W_HB[] = {{AT_SPD, 16}, {AT_ACC, 11}, {AT_AGI, 10}, {AT_CAR, 10}, {AT_BAL, 8}, {AT_ELU, 10}, {AT_TRK, 8}, {AT_JUK, 6}, {AT_SPN, 4}, {AT_SFA, 4}, {AT_CTH, 5}, {AT_AWR, 8}, WEND};
static const W W_FB[] = {{AT_RBK, 26}, {AT_PBK, 12}, {AT_STR, 16}, {AT_TRK, 12}, {AT_CAR, 10}, {AT_CTH, 8}, {AT_AWR, 10}, {AT_SPD, 6}, WEND};
static const W W_WR[] = {{AT_SPD, 18}, {AT_ACC, 8}, {AT_AGI, 8}, {AT_CTH, 16}, {AT_CIT, 10}, {AT_RTE, 14}, {AT_REL, 8}, {AT_SPC, 6}, {AT_JMP, 6}, {AT_AWR, 6}, WEND};
static const W W_TE[] = {{AT_CTH, 16}, {AT_CIT, 8}, {AT_RTE, 10}, {AT_SPD, 10}, {AT_RBK, 14}, {AT_PBK, 10}, {AT_STR, 12}, {AT_AWR, 10}, {AT_JMP, 4}, {AT_TRK, 6}, WEND};
static const W W_OL[] = {{AT_PBK, 24}, {AT_RBK, 24}, {AT_STR, 20}, {AT_TEC, 14}, {AT_AWR, 12}, {AT_AGI, 6}, WEND};
static const W W_DE[] = {{AT_POW, 20}, {AT_BSH, 18}, {AT_STR, 16}, {AT_SPD, 12}, {AT_ACC, 10}, {AT_TAK, 10}, {AT_PUR, 8}, {AT_AWR, 6}, WEND};
static const W W_DT[] = {{AT_STR, 24}, {AT_BSH, 22}, {AT_POW, 16}, {AT_TAK, 12}, {AT_PUR, 6}, {AT_AWR, 10}, {AT_ACC, 10}, WEND};
static const W W_OLB[] = {{AT_TAK, 14}, {AT_PUR, 14}, {AT_SPD, 12}, {AT_POW, 10}, {AT_BSH, 10}, {AT_ZCV, 10}, {AT_MCV, 6}, {AT_AWR, 12}, {AT_STR, 6}, {AT_ACC, 6}, WEND};
static const W W_MLB[] = {{AT_TAK, 18}, {AT_PUR, 14}, {AT_AWR, 16}, {AT_BSH, 12}, {AT_ZCV, 12}, {AT_SPD, 8}, {AT_STR, 10}, {AT_MCV, 4}, {AT_POW, 6}, WEND};
static const W W_CB[] = {{AT_MCV, 20}, {AT_ZCV, 16}, {AT_SPD, 18}, {AT_ACC, 8}, {AT_AGI, 8}, {AT_AWR, 10}, {AT_JMP, 6}, {AT_CTH, 4}, {AT_TAK, 4}, {AT_PUR, 6}, WEND};
static const W W_FS[] = {{AT_ZCV, 20}, {AT_SPD, 14}, {AT_AWR, 16}, {AT_MCV, 10}, {AT_TAK, 10}, {AT_PUR, 12}, {AT_CTH, 6}, {AT_JMP, 6}, {AT_ACC, 6}, WEND};
static const W W_SS[] = {{AT_TAK, 16}, {AT_ZCV, 14}, {AT_SPD, 12}, {AT_AWR, 14}, {AT_PUR, 12}, {AT_MCV, 10}, {AT_STR, 8}, {AT_POW, 6}, {AT_ACC, 8}, WEND};
static const W W_K[] = {{AT_KPW, 45}, {AT_KAC, 45}, {AT_CON, 10}, WEND};
static const W W_P[] = {{AT_KPW, 45}, {AT_KAC, 40}, {AT_CON, 15}, WEND};

static const W* weights_for(int pos) {
    switch (pos) {
    case P_QB: return W_QB;
    case P_HB: return W_HB;
    case P_FB: return W_FB;
    case P_WR: return W_WR;
    case P_TE: return W_TE;
    case P_DE: return W_DE;
    case P_DT: return W_DT;
    case P_OLB: return W_OLB;
    case P_MLB: return W_MLB;
    case P_CB: return W_CB;
    case P_FS: return W_FS;
    case P_SS: return W_SS;
    case P_K: return W_K;
    case P_P: return W_P;
    default: return W_OL;
    }
}

int ovr_at(const Player& p, int pos) {
    const W* w = weights_for(pos);
    int sum = 0, tw = 0;
    for (; w->a != 255; w++) { sum += p.a[w->a] * w->w; tw += w->w; }
    int v = (sum + tw / 2) / tw;
    // stretch so that elite players reach the 90s and depth players sit in the 50-60s
    v = 72 + (v - 75) * 14 / 10;
    if (pos != p.pos && pos_group(pos) != pos_group(p.pos)) v -= 4;   // unfamiliarity
    return rg_clamp(v, 25, 99);
}
int compute_ovr(const Player& p) { return ovr_at(p, p.pos); }

// ---------------------------------------------------------------------------
// Attribute templates: mean for a base-75 player, and slope (percent of the
// base deviation that applies). Unlisted attributes are 15..45.
struct T { uint8_t a, mean, slope; };
#define TEND {255, 0, 0}
static const T T_QB[] = {{AT_SPD, 70, 30}, {AT_ACC, 74, 30}, {AT_STR, 62, 20}, {AT_AGI, 70, 30}, {AT_STA, 82, 20}, {AT_AWR, 75, 100}, {AT_THP, 84, 80}, {AT_SAC, 78, 100}, {AT_MAC, 75, 100}, {AT_DAC, 70, 100}, {AT_TOR, 74, 100}, {AT_PMO, 70, 100}, {AT_CAR, 60, 20}, {AT_BAL, 60, 20}, {AT_ELU, 55, 30}, {AT_JUK, 50, 30}, {AT_SPN, 45, 20}, {AT_CTH, 40, 0}, TEND};
static const T T_HB[] = {{AT_SPD, 88, 50}, {AT_ACC, 88, 50}, {AT_STR, 66, 30}, {AT_AGI, 86, 50}, {AT_STA, 82, 30}, {AT_AWR, 70, 100}, {AT_CAR, 78, 100}, {AT_BAL, 76, 100}, {AT_TRK, 70, 100}, {AT_SFA, 66, 100}, {AT_JUK, 74, 100}, {AT_SPN, 70, 100}, {AT_ELU, 76, 100}, {AT_CTH, 62, 60}, {AT_CIT, 50, 40}, {AT_RTE, 50, 50}, {AT_REL, 45, 30}, {AT_PBK, 45, 40}, {AT_RBK, 40, 30}, {AT_JMP, 60, 20}, TEND};
static const T T_FB[] = {{AT_SPD, 74, 30}, {AT_ACC, 76, 30}, {AT_STR, 78, 50}, {AT_AGI, 66, 30}, {AT_STA, 84, 30}, {AT_AWR, 70, 100}, {AT_CAR, 72, 80}, {AT_BAL, 72, 60}, {AT_TRK, 74, 100}, {AT_SFA, 70, 80}, {AT_RBK, 72, 100}, {AT_PBK, 66, 100}, {AT_CTH, 60, 60}, {AT_RTE, 40, 30}, {AT_JUK, 40, 20}, {AT_ELU, 45, 20}, TEND};
static const T T_WR[] = {{AT_SPD, 90, 50}, {AT_ACC, 89, 50}, {AT_STR, 55, 20}, {AT_AGI, 88, 50}, {AT_STA, 82, 30}, {AT_AWR, 70, 100}, {AT_CTH, 76, 100}, {AT_CIT, 70, 100}, {AT_RTE, 74, 100}, {AT_REL, 72, 100}, {AT_JMP, 78, 80}, {AT_SPC, 70, 100}, {AT_CAR, 62, 40}, {AT_ELU, 64, 60}, {AT_JUK, 64, 60}, {AT_BAL, 62, 40}, {AT_SPN, 55, 40}, {AT_RBK, 40, 30}, {AT_TRK, 40, 20}, {AT_SFA, 50, 30}, TEND};
static const T T_TE[] = {{AT_SPD, 80, 40}, {AT_ACC, 81, 40}, {AT_STR, 76, 40}, {AT_AGI, 74, 40}, {AT_STA, 82, 30}, {AT_AWR, 72, 100}, {AT_CTH, 75, 100}, {AT_CIT, 69, 100}, {AT_RTE, 67, 100}, {AT_REL, 62, 80}, {AT_JMP, 70, 50}, {AT_SPC, 60, 80}, {AT_RBK, 64, 100}, {AT_PBK, 60, 100}, {AT_TEC, 55, 60}, {AT_TRK, 64, 60}, {AT_CAR, 64, 40}, {AT_BAL, 66, 40}, {AT_SFA, 55, 40}, {AT_ELU, 45, 30}, TEND};
static const T T_OL[] = {{AT_SPD, 54, 10}, {AT_ACC, 68, 30}, {AT_STR, 84, 60}, {AT_AGI, 58, 20}, {AT_STA, 84, 30}, {AT_AWR, 72, 100}, {AT_PBK, 75, 100}, {AT_RBK, 75, 100}, {AT_TEC, 72, 100}, {AT_BAL, 60, 20}, TEND};
static const T T_DE[] = {{AT_SPD, 80, 40}, {AT_ACC, 82, 40}, {AT_STR, 80, 60}, {AT_AGI, 74, 40}, {AT_STA, 80, 30}, {AT_AWR, 70, 100}, {AT_POW, 74, 100}, {AT_BSH, 74, 100}, {AT_TAK, 72, 100}, {AT_PUR, 70, 100}, {AT_ZCV, 35, 20}, {AT_MCV, 30, 20}, {AT_TEC, 60, 60}, {AT_JMP, 60, 20}, TEND};
static const T T_DT[] = {{AT_SPD, 62, 30}, {AT_ACC, 74, 30}, {AT_STR, 88, 60}, {AT_AGI, 64, 30}, {AT_STA, 78, 30}, {AT_AWR, 70, 100}, {AT_POW, 70, 100}, {AT_BSH, 76, 100}, {AT_TAK, 72, 100}, {AT_PUR, 62, 80}, {AT_TEC, 60, 60}, TEND};
static const T T_OLB[] = {{AT_SPD, 82, 40}, {AT_ACC, 84, 40}, {AT_STR, 72, 40}, {AT_AGI, 78, 40}, {AT_STA, 82, 30}, {AT_AWR, 70, 100}, {AT_TAK, 74, 100}, {AT_PUR, 74, 100}, {AT_POW, 66, 100}, {AT_BSH, 66, 100}, {AT_ZCV, 60, 100}, {AT_MCV, 52, 100}, {AT_CTH, 45, 30}, {AT_JMP, 66, 30}, TEND};
static const T T_MLB[] = {{AT_SPD, 76, 40}, {AT_ACC, 80, 40}, {AT_STR, 76, 40}, {AT_AGI, 72, 40}, {AT_STA, 84, 30}, {AT_AWR, 74, 100}, {AT_TAK, 78, 100}, {AT_PUR, 74, 100}, {AT_POW, 58, 80}, {AT_BSH, 72, 100}, {AT_ZCV, 64, 100}, {AT_MCV, 46, 80}, {AT_CTH, 45, 30}, {AT_JMP, 64, 30}, TEND};
static const T T_CB[] = {{AT_SPD, 91, 50}, {AT_ACC, 90, 50}, {AT_STR, 52, 20}, {AT_AGI, 88, 50}, {AT_STA, 84, 30}, {AT_AWR, 70, 100}, {AT_MCV, 76, 100}, {AT_ZCV, 72, 100}, {AT_TAK, 58, 80}, {AT_PUR, 70, 80}, {AT_JMP, 82, 60}, {AT_CTH, 56, 50}, {AT_POW, 30, 20}, {AT_BSH, 35, 20}, {AT_CIT, 45, 30}, {AT_SPC, 45, 30}, {AT_CAR, 55, 30}, {AT_ELU, 60, 30}, {AT_JUK, 60, 30}, TEND};
static const T T_FS[] = {{AT_SPD, 88, 50}, {AT_ACC, 88, 50}, {AT_STR, 60, 20}, {AT_AGI, 84, 40}, {AT_STA, 84, 30}, {AT_AWR, 72, 100}, {AT_ZCV, 74, 100}, {AT_MCV, 64, 100}, {AT_TAK, 66, 100}, {AT_PUR, 76, 100}, {AT_JMP, 78, 60}, {AT_CTH, 58, 50}, {AT_POW, 40, 30}, {AT_BSH, 45, 30}, {AT_CAR, 52, 30}, {AT_ELU, 55, 30}, TEND};
static const T T_SS[] = {{AT_SPD, 86, 50}, {AT_ACC, 87, 50}, {AT_STR, 66, 30}, {AT_AGI, 80, 40}, {AT_STA, 84, 30}, {AT_AWR, 72, 100}, {AT_ZCV, 68, 100}, {AT_MCV, 60, 100}, {AT_TAK, 72, 100}, {AT_PUR, 76, 100}, {AT_POW, 55, 80}, {AT_BSH, 55, 60}, {AT_JMP, 76, 50}, {AT_CTH, 50, 50}, {AT_CAR, 50, 30}, TEND};
static const T T_K[] = {{AT_SPD, 50, 0}, {AT_ACC, 55, 0}, {AT_STR, 45, 0}, {AT_AGI, 55, 0}, {AT_STA, 70, 0}, {AT_AWR, 60, 60}, {AT_KPW, 76, 100}, {AT_KAC, 74, 100}, {AT_CON, 70, 100}, {AT_THP, 40, 0}, TEND};
static const T T_P[] = {{AT_SPD, 52, 0}, {AT_ACC, 55, 0}, {AT_STR, 48, 0}, {AT_AGI, 55, 0}, {AT_STA, 70, 0}, {AT_AWR, 60, 60}, {AT_KPW, 76, 100}, {AT_KAC, 71, 100}, {AT_CON, 68, 100}, {AT_THP, 45, 0}, TEND};

static const T* template_for(int pos) {
    switch (pos) {
    case P_QB: return T_QB;
    case P_HB: return T_HB;
    case P_FB: return T_FB;
    case P_WR: return T_WR;
    case P_TE: return T_TE;
    case P_DE: return T_DE;
    case P_DT: return T_DT;
    case P_OLB: return T_OLB;
    case P_MLB: return T_MLB;
    case P_CB: return T_CB;
    case P_FS: return T_FS;
    case P_SS: return T_SS;
    case P_K: return T_K;
    case P_P: return T_P;
    default: return T_OL;
    }
}

static void bump(Player& p, int a, int d) { p.a[a] = (uint8_t)rg_clamp((int)p.a[a] + d, 15, 99); }

// Team style tendencies are baked into the generated rosters so that every
// style also plays differently on the field (attributes drive gameplay).
static void apply_style(Player& p, int off, int def) {
    int pos = p.pos;
    switch (off) {
    case OS_AIR_RAID:
        if (pos == P_QB) { bump(p, AT_THP, 4); bump(p, AT_DAC, 3); bump(p, AT_PMO, -2); }
        if (pos == P_WR) { bump(p, AT_SPD, 2); bump(p, AT_RTE, 2); }
        if (pos_is_ol(pos)) { bump(p, AT_PBK, 3); bump(p, AT_RBK, -2); }
        break;
    case OS_WEST_COAST:
        if (pos == P_QB) { bump(p, AT_SAC, 4); bump(p, AT_MAC, 4); bump(p, AT_TOR, 2); bump(p, AT_THP, -2); }
        if (pos == P_WR || pos == P_TE) { bump(p, AT_RTE, 4); bump(p, AT_CTH, 2); }
        if (pos == P_HB) bump(p, AT_CTH, 5);
        break;
    case OS_GROUND_POUND:
        if (pos == P_HB || pos == P_FB) { bump(p, AT_TRK, 5); bump(p, AT_BAL, 3); bump(p, AT_CAR, 3); }
        if (pos_is_ol(pos)) { bump(p, AT_RBK, 5); bump(p, AT_STR, 2); bump(p, AT_PBK, -2); }
        if (pos == P_TE) bump(p, AT_RBK, 4);
        if (pos == P_QB) bump(p, AT_THP, -2);
        break;
    case OS_SPREAD_OPTION:
        if (pos == P_QB) { bump(p, AT_SPD, 12); bump(p, AT_ACC, 8); bump(p, AT_AGI, 8); bump(p, AT_ELU, 10); bump(p, AT_CAR, 8); bump(p, AT_JUK, 8); bump(p, AT_THP, -3); bump(p, AT_DAC, -2); }
        if (pos == P_HB) bump(p, AT_SPD, 2);
        break;
    case OS_VERTICAL:
        if (pos == P_WR) { bump(p, AT_SPD, 4); bump(p, AT_CIT, 2); bump(p, AT_JMP, 3); bump(p, AT_SPC, 2); }
        if (pos == P_QB) { bump(p, AT_THP, 5); bump(p, AT_DAC, 4); bump(p, AT_SAC, -2); }
        if (pos_is_ol(pos)) bump(p, AT_PBK, 2);
        break;
    default: break;
    }
    switch (def) {
    case DS_BLITZ:
        if (pos_is_dl(pos) || pos == P_OLB) { bump(p, AT_POW, 4); bump(p, AT_SPD, 1); }
        if (pos == P_MLB) bump(p, AT_POW, 5);
        if (pos == P_CB) { bump(p, AT_MCV, 2); bump(p, AT_ZCV, -2); }
        break;
    case DS_COVER2:
        if (pos_is_db(pos)) { bump(p, AT_ZCV, 5); bump(p, AT_MCV, -2); }
        if (pos_is_lb(pos)) bump(p, AT_ZCV, 4);
        break;
    case DS_MAN_PRESS:
        if (pos == P_CB) { bump(p, AT_MCV, 6); bump(p, AT_SPD, 1); }
        if (pos == P_FS || pos == P_SS) bump(p, AT_MCV, 3);
        break;
    case DS_34_HYBRID:
        if (pos == P_OLB) { bump(p, AT_POW, 5); bump(p, AT_SPD, 2); }
        if (pos == P_DT) { bump(p, AT_STR, 3); bump(p, AT_BSH, 3); }
        break;
    case DS_BEND:
        if (pos_is_dl(pos) || pos_is_lb(pos) || pos_is_db(pos)) { bump(p, AT_TAK, 4); bump(p, AT_PUR, 3); bump(p, AT_AWR, 2); bump(p, AT_POW, -2); }
        break;
    default: break;
    }
}

static int pick_number(League& L, int team, int pos, Rng& rng) {
    int lo1 = 1, hi1 = 99, lo2 = 0, hi2 = -1;
    switch (pos) {
    case P_QB: case P_K: case P_P: lo1 = 1; hi1 = 19; break;
    case P_HB: case P_FB: lo1 = 20; hi1 = 49; break;
    case P_WR: lo1 = 10; hi1 = 19; lo2 = 80; hi2 = 89; break;
    case P_TE: lo1 = 80; hi1 = 89; lo2 = 40; hi2 = 49; break;
    case P_DE: lo1 = 90; hi1 = 99; lo2 = 50; hi2 = 59; break;
    case P_DT: lo1 = 90; hi1 = 99; lo2 = 70; hi2 = 79; break;
    case P_OLB: case P_MLB: lo1 = 40; hi1 = 59; break;
    case P_CB: lo1 = 20; hi1 = 39; break;
    case P_FS: case P_SS: lo1 = 20; hi1 = 49; break;
    default: lo1 = 60; hi1 = 79; break;
    }
    bool used[100];
    memset(used, 0, sizeof used);
    if (team < NUM_TEAMS) {
        const TeamRoster& r = L.rosters[team];
        for (int i = 0; i < r.count; i++) used[L.players[r.ids[i]].number % 100] = true;
    }
    for (int tries = 0; tries < 60; tries++) {
        bool alt = hi2 >= lo2 && rng.chance(0.35f);
        int n = alt ? rng.range(lo2, hi2) : rng.range(lo1, hi1);
        if (!used[n]) return n;
    }
    for (int n = 1; n < 100; n++) if (!used[n]) return n;
    return 0;
}

uint16_t generate_player(League& L, Rng& rng, int pos, int tier, int team, int age) {
    if (L.nplayers >= MAX_PLAYERS) return 0xFFFF;
    uint16_t id = L.nplayers++;
    Player& p = L.players[id];
    memset(&p, 0, sizeof p);
    p.pos = (uint8_t)pos;
    p.first = (uint8_t)rng.range(0, num_first_names() - 1);
    p.last = (uint8_t)rng.range(0, num_last_names() - 1);
    p.team = (uint8_t)team;
    p.age = (uint8_t)age;
    p.skin = (uint8_t)rng.range(0, 3);
    int strength = team < NUM_TEAMS ? g_teams[team].strength : 0;
    static const int tier_off[5] = {7, 0, -8, -13, -17};
    float base = 77.0f + strength * 2.6f + tier_off[rg_clamp(tier, 0, 4)] + rng.gauss() * 3.5f;
    // age curve: young players are rawer, veterans peak around 27-30
    if (age <= 22) base -= 3;
    else if (age >= 33) base -= 2;
    for (int a = 0; a < AT_COUNT; a++) p.a[a] = (uint8_t)rng.range(15, 45);
    for (const T* t = template_for(pos); t->a != 255; t++) {
        float v = t->mean + (base - 75.0f) * t->slope / 100.0f + rng.gauss() * (t->slope ? 4.0f : 3.0f);
        p.a[t->a] = (uint8_t)rg_clamp((int)(v + 0.5f), 15, 99);
    }
    if (team < NUM_TEAMS) apply_style(p, g_teams[team].off_style, g_teams[team].def_style);
    p.ovr = (uint8_t)compute_ovr(p);
    float r = rng.unit();
    int boost = p.ovr >= 85 ? 2 : (p.ovr >= 78 ? 1 : 0);
    p.dev = r < 0.02f + 0.03f * boost ? 3 : (r < 0.10f + 0.06f * boost ? 2 : (r < 0.30f + 0.08f * boost ? 1 : 0));
    if (age <= 23 && rng.chance(0.25f)) p.dev = (uint8_t)rg_min(3, p.dev + 1);
    p.number = (uint8_t)pick_number(L, team, pos, rng);
    if (team < NUM_TEAMS) roster_add(L, team, id);
    return id;
}

void roster_add(League& L, int team, uint16_t pid) {
    TeamRoster& r = L.rosters[team];
    if (r.count >= ROSTER_MAX) return;
    for (int i = 0; i < r.count; i++) if (r.ids[i] == pid) return;
    r.ids[r.count++] = pid;
    L.players[pid].team = (uint8_t)team;
}

void roster_remove(League& L, int team, uint16_t pid) {
    TeamRoster& r = L.rosters[team];
    for (int i = 0; i < r.count; i++)
        if (r.ids[i] == pid) {
            r.ids[i] = r.ids[--r.count];
            break;
        }
    for (int p = 0; p < P_COUNT; p++)
        for (int d = 0; d < DEPTH_N; d++)
            if (r.depth[p][d] == pid) r.depth[p][d] = 0xFFFF;
}

int roster_count_pos(const League& L, int team, int pos) {
    const TeamRoster& r = L.rosters[team];
    int n = 0;
    for (int i = 0; i < r.count; i++) if (L.players[r.ids[i]].pos == pos) n++;
    return n;
}

// Out-of-position fallback order for the automatic depth chart.
static const int8_t s_fallback[P_COUNT][4] = {
    /*QB*/ {P_HB, -1, -1, -1},          /*HB*/ {P_FB, P_WR, -1, -1},      /*FB*/ {P_HB, P_TE, -1, -1},
    /*WR*/ {P_TE, P_HB, -1, -1},        /*TE*/ {P_FB, P_WR, P_LT, -1},    /*LT*/ {P_RT, P_LG, P_RG, P_C},
    /*LG*/ {P_RG, P_C, P_LT, P_RT},     /*C*/ {P_LG, P_RG, P_LT, -1},     /*RG*/ {P_LG, P_C, P_RT, P_LT},
    /*RT*/ {P_LT, P_RG, P_LG, P_C},     /*DE*/ {P_DT, P_OLB, -1, -1},     /*DT*/ {P_DE, P_MLB, -1, -1},
    /*OLB*/ {P_MLB, P_DE, P_SS, -1},    /*MLB*/ {P_OLB, P_SS, -1, -1},    /*CB*/ {P_FS, P_SS, -1, -1},
    /*FS*/ {P_SS, P_CB, -1, -1},        /*SS*/ {P_FS, P_CB, P_OLB, -1},   /*K*/ {P_P, -1, -1, -1},
    /*P*/ {P_K, -1, -1, -1},
};

// Depth candidates for one position, best first: primary position by OVR,
// then fallback positions by rating at this spot. Injured players stay on
// the chart (depth_player() skips them) so they return when healthy.
static int depth_candidates(const League& L, int team, int pos, int* cand) {
    const TeamRoster& r = L.rosters[team];
    int score[ROSTER_MAX], n = 0;
    for (int i = 0; i < r.count; i++) {
        const Player& p = L.players[r.ids[i]];
        int s = -1;
        if (p.pos == pos) s = 1000 + p.ovr;
        else
            for (int f = 0; f < 4; f++)
                if (s_fallback[pos][f] == p.pos) { s = ovr_at(p, pos) - 10 * f; break; }
        if (s < 0) continue;
        if (p.injury) s -= 2000;      // healthy players ahead of injured ones
        cand[n] = r.ids[i];
        score[n] = s;
        n++;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && score[j] > score[j - 1]; j--) {
            rg_swap(score[j], score[j - 1]);
            rg_swap(cand[j], cand[j - 1]);
        }
    return n;
}

void roster_merge_depth(League& L, int team) {
    TeamRoster& r = L.rosters[team];
    for (int pos = 0; pos < P_COUNT; pos++) {
        uint16_t keep[DEPTH_N];
        int nk = 0;
        // keep the user's order for players still on the roster
        for (int d = 0; d < DEPTH_N; d++) {
            uint16_t id = r.depth[pos][d];
            if (id == 0xFFFF || id >= L.nplayers || L.players[id].team != team) continue;
            bool dup = false;
            for (int k = 0; k < nk; k++) if (keep[k] == id) dup = true;
            if (!dup) keep[nk++] = id;
        }
        int cand[ROSTER_MAX];
        int n = depth_candidates(L, team, pos, cand);
        for (int i = 0; i < n && nk < DEPTH_N; i++) {
            bool listed = false;
            for (int k = 0; k < nk; k++) if (keep[k] == cand[i]) listed = true;
            if (!listed) keep[nk++] = (uint16_t)cand[i];
        }
        for (int d = 0; d < DEPTH_N; d++) r.depth[pos][d] = d < nk ? keep[d] : 0xFFFF;
    }
}

void roster_sort_depth(League& L, int team) {
    TeamRoster& r = L.rosters[team];
    for (int pos = 0; pos < P_COUNT; pos++) {
        int cand[ROSTER_MAX];
        int n = depth_candidates(L, team, pos, cand);
        for (int d = 0; d < DEPTH_N; d++) r.depth[pos][d] = d < n ? (uint16_t)cand[d] : 0xFFFF;
    }
}

int depth_player(const League& L, int team, int pos, int idx) {
    if (team < 0 || team >= NUM_TEAMS || pos < 0 || pos >= P_COUNT || idx < 0 || idx >= DEPTH_N) return -1;
    // the idx-th healthy player on the chart (injured players are skipped)
    int n = 0;
    for (int d = 0; d < DEPTH_N; d++) {
        uint16_t id = L.rosters[team].depth[pos][d];
        if (id == 0xFFFF || id >= L.nplayers || L.players[id].injury) continue;
        if (n++ == idx) return id;
    }
    return -1;
}

static int dp_ovr(const League& L, int team, int pos, int idx) {
    int id = depth_player(L, team, pos, idx);
    if (id < 0) return 40;
    return ovr_at(L.players[id], pos);
}

int unit_rating(const League& L, int team, int unit) {
    switch (unit) {
    case 0: return dp_ovr(L, team, P_QB, 0);
    case 1: return dp_ovr(L, team, P_HB, 0);
    case 2: return (dp_ovr(L, team, P_WR, 0) * 4 + dp_ovr(L, team, P_WR, 1) * 3 + dp_ovr(L, team, P_WR, 2) * 2) / 9;
    case 3: return dp_ovr(L, team, P_TE, 0);
    case 4: return (dp_ovr(L, team, P_LT, 0) + dp_ovr(L, team, P_LG, 0) + dp_ovr(L, team, P_C, 0) + dp_ovr(L, team, P_RG, 0) + dp_ovr(L, team, P_RT, 0)) / 5;
    case 5: return (dp_ovr(L, team, P_DE, 0) + dp_ovr(L, team, P_DE, 1) + dp_ovr(L, team, P_DT, 0) + dp_ovr(L, team, P_DT, 1)) / 4;
    case 6: return (dp_ovr(L, team, P_OLB, 0) + dp_ovr(L, team, P_OLB, 1) + dp_ovr(L, team, P_MLB, 0)) / 3;
    case 7: return (dp_ovr(L, team, P_CB, 0) * 3 + dp_ovr(L, team, P_CB, 1) * 3 + dp_ovr(L, team, P_CB, 2) + dp_ovr(L, team, P_FS, 0) * 2 + dp_ovr(L, team, P_SS, 0) * 2) / 11;
    default: return (dp_ovr(L, team, P_K, 0) + dp_ovr(L, team, P_P, 0)) / 2;
    }
}

int team_off_rating(const League& L, int team) {
    int v = unit_rating(L, team, 0) * 30 + unit_rating(L, team, 1) * 11 + unit_rating(L, team, 2) * 24 +
            unit_rating(L, team, 3) * 7 + unit_rating(L, team, 4) * 28;
    return rg_clamp(v / 100, 30, 99);
}
int team_def_rating(const League& L, int team) {
    int v = unit_rating(L, team, 5) * 36 + unit_rating(L, team, 6) * 26 + unit_rating(L, team, 7) * 38;
    return rg_clamp(v / 100, 30, 99);
}
int team_ovr(const League& L, int team) {
    int v = team_off_rating(L, team) * 49 + team_def_rating(L, team) * 45 + unit_rating(L, team, 8) * 6;
    return rg_clamp(v / 100, 30, 99);
}

// 30-man roster: 15 offense, 13 defense, K, P
static const struct { uint8_t pos, n; } s_roster_plan[] = {
    {P_QB, 2}, {P_HB, 2}, {P_WR, 4}, {P_TE, 1}, {P_LT, 1}, {P_LG, 1}, {P_C, 1}, {P_RG, 1}, {P_RT, 1}, {P_LG, 1},
    {P_DE, 2}, {P_DT, 2}, {P_OLB, 2}, {P_MLB, 2}, {P_CB, 3}, {P_FS, 1}, {P_SS, 1}, {P_K, 1}, {P_P, 1},
};

void league_generate(League& L, uint32_t seed) {
    memset(&L, 0, sizeof L);
    L.seed = seed;
    Rng rng(seed);
    for (int t = 0; t < NUM_TEAMS; t++) {
        L.rosters[t].count = 0;
        for (size_t k = 0; k < sizeof(s_roster_plan) / sizeof(s_roster_plan[0]); k++) {
            int pos = s_roster_plan[k].pos;
            int already = roster_count_pos(L, t, pos);
            for (int i = 0; i < s_roster_plan[k].n; i++) {
                int idx = already + i;
                int tier = idx == 0 ? (rng.chance(0.25f) ? 0 : 1) : (idx == 1 && (pos == P_WR || pos == P_DE || pos == P_DT || pos == P_OLB || pos == P_CB || pos == P_MLB) ? 1 : 2);
                if (pos == P_WR && idx == 2) tier = rng.chance(0.5f) ? 1 : 2;
                if (pos == P_WR && idx == 3) tier = 3;
                if (pos == P_CB && idx == 2) tier = 2;
                if (pos == P_LG && idx == 1) tier = 2;
                if (pos == P_MLB && idx == 1) tier = 2;
                int age = tier <= 1 ? rng.range(23, 33) : rng.range(21, 29);
                generate_player(L, rng, pos, tier, t, age);
            }
        }
        roster_sort_depth(L, t);
    }
    // free-agent pool
    static const uint8_t fa_pos[] = {P_QB, P_HB, P_WR, P_WR, P_TE, P_LT, P_LG, P_C, P_DE, P_DT, P_OLB, P_MLB, P_CB, P_CB, P_FS, P_SS, P_K, P_P};
    for (int i = 0; i < 54; i++) {
        int pos = fa_pos[i % sizeof(fa_pos)];
        generate_player(L, rng, pos, rng.chance(0.2f) ? 2 : 3, TEAM_FA, rng.range(24, 34));
    }
}

void league_compact(League& L) {
    static uint16_t remap[MAX_PLAYERS];
    uint16_t n = 0;
    for (uint16_t i = 0; i < L.nplayers; i++) {
        if (L.players[i].team == TEAM_RETIRED) { remap[i] = 0xFFFF; continue; }
        remap[i] = n;
        if (n != i) L.players[n] = L.players[i];
        n++;
    }
    L.nplayers = n;
    for (int t = 0; t < NUM_TEAMS; t++) {
        TeamRoster& r = L.rosters[t];
        int c = 0;
        for (int i = 0; i < r.count; i++)
            if (remap[r.ids[i]] != 0xFFFF) r.ids[c++] = remap[r.ids[i]];
        r.count = (uint8_t)c;
        for (int p = 0; p < P_COUNT; p++)
            for (int d = 0; d < DEPTH_N; d++)
                if (r.depth[p][d] != 0xFFFF) r.depth[p][d] = remap[r.depth[p][d]];
    }
}

void player_fix_number(League& L, int team, uint16_t pid, Rng& rng) {
    if (team < 0 || team >= NUM_TEAMS || pid >= L.nplayers) return;
    const TeamRoster& r = L.rosters[team];
    bool clash = false;
    for (int i = 0; i < r.count; i++)
        if (r.ids[i] != pid && L.players[r.ids[i]].number == L.players[pid].number) clash = true;
    if (clash) L.players[pid].number = (uint8_t)pick_number(L, team, L.players[pid].pos, rng);
}
