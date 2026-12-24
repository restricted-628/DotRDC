/* Exercise the linked rules and AI using a controlled ring of summon squares.
 * Consecutive calls must not inherit the previous board's matches. */
extern int Ta_IsExzodia(int), TaLogic_Default_IsExzodia(int);
extern int TaLogic017_IsExzodia(int), TaLogic_Seto_IsExzodia(int);
static int (*const count[])(int) = {
    Ta_IsExzodia, TaLogic_Default_IsExzodia, TaLogic017_IsExzodia, TaLogic_Seto_IsExzodia
};
static int owner, head, pieces, curse, spell, hidden, enemy, duplicate;
static int blocked_flag, unrelated;
static volatile unsigned checks, failures, first, bad[4];
static const int cards[] = {56,57,54,55};
int SzDuel_GetUnitCardNo(int side, int unit) {
    (void)side;
    if (unit && unit == unrelated) return 59;
    return unit ? cards[(unit-1)&3] : head;
}
int Ta_GetSommonPiecePreference(int side, unsigned n) { (void)side; return n; }
int SzDuel_GetMapUnit(int x, int z) {
    (void)z;
    return x==4 ? duplicate : x<4 && (pieces & (1<<x));
}
int SzDuel_GetMapUnitID(int x, int z) {
    if (!SzDuel_GetMapUnit(x,z)) return -1;
    return ((owner ^ ((enemy>>x)&1)) << 8) | (x+1);
}
int SzDuel_GetUnitCurseRest(int side, int unit) { (void)side; return curse==unit; }
int SzDuel_GetUnitSpellRest(int side, int unit) { (void)side; return spell==unit; }
int SzDuel_GetUnitStatus(int side, int unit, int flag) {
    (void)side;
    if (flag==4) return hidden!=unit;
    return unit==2 && flag==blocked_flag-1;
}
static void verify(unsigned which, int want, int line) {
    int got=count[which](owner);
    ++checks;
    if (got!=want) {
        ++bad[which];
        if (!failures++) first=line;
    }
}
#define CHECK(n) verify(i,(n),__LINE__)
__attribute__((noinline)) int result(void) { return failures!=0; }

int main(void) {
    for (owner=0;owner<2;++owner) for (unsigned i=0;i<4;++i) {
        head=58;
        pieces=15; CHECK(4);
        pieces=0; CHECK(0);
        for (pieces=0;pieces<16;++pieces) {
            int n=0;
            for (int j=0;j<4;++j) n+=(pieces>>j)&1;
            CHECK(n);
        }
        pieces=15;
        duplicate=1; CHECK(4); duplicate=0;
        enemy=2; CHECK(3); enemy=0;
        curse=1; CHECK(3); curse=0;
        spell=2; CHECK(3); spell=0;
        hidden=3; CHECK(i ? 4 : 3); hidden=0;
        blocked_flag=1; CHECK(i ? 4 : 3);
        blocked_flag=2; CHECK(i ? 4 : 3); blocked_flag=0;
        unrelated=4; CHECK(3); unrelated=0;
        duplicate=1; curse=1; CHECK(4); duplicate=curse=0;
        head=0; CHECK(0);
    }
    return result();
}
