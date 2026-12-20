/* Campaign strategy is selected by the retail controller ID in SzDuel_Act.
 * The PS2 controllers queue pad commands. Here their goals feed the native
 * duel actions, which own legality, effects, frame pacing and presentation. */
enum {
 AI_SETO=1, AI_WEEVIL, AI_REX, AI_KEITH, AI_ISHTAR, AI_NECROMANCER,
 AI_DARKNESS, AI_LABYRINTH, AI_PEGASUS, AI_RICHARD, AI_MAKO=14, AI_MANAWYDDAN=20
};
enum { AI_SIDE=1, AI_NO_CELL=49, AI_NO_HAND=5 };
typedef struct {unsigned id;bool aggressive;} campaign_ai_t;
typedef struct {unsigned first,second,card;int value;} campaign_play_t;
static const u8 weevil_guard[]={17,23,22,21,11};
static const u8 ishtar_guard[]={24,25,23};
static const u8 ishtar_patrol[]={2,6,34,32,46,42,14,16};
static const u8 pegasus_guard[]={16,19};
static const u8 rex_columns[]={2,4,0,6};
static const u8 keith_entries[]={18,16,0,6},keith_exits[]={30,32,42,48};

static int campaign_ai_distance(unsigned a,unsigned b) {
 return abs((int)(a%7)-(int)(b%7))+abs((int)(a/7)-(int)(b/7));
}
static unsigned campaign_ai_cell(const tutorial_unit_t *u) {return u->z*7+u->x;}
static int campaign_ai_owner(const tutorial_unit_t *u) {
 for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<11;++slot)
  if(u==&t.units[side][slot])return (int)(side^((u->flags&2u)!=0));
 return -1;
}
static unsigned campaign_ai_slot_count(unsigned first) {
 unsigned count=0;
 for(unsigned i=first;i<first+5;++i)count+=t.units[AI_SIDE][i].active;
 return count;
}
static bool campaign_ai_weevil_active(void) {
 bool reserve=false;
 for(unsigned side=0;side<2;++side)for(unsigned slot=1;slot<11;++slot) {
  const tutorial_unit_t *u=&t.units[side][slot];
  if(!u->active||(side^((u->flags&2u)!=0))!=AI_SIDE)continue;
  if(u->card==402||u->card==403||u->card==422)return true;
  reserve|=u->card==848||u->card==798;
 }
 if(reserve)return false;
 for(int i=0;i<SzDuel_GetHandCount(AI_SIDE);++i) {
  unsigned card=SzDuel_InqHand(AI_SIDE,i)&4095;
  if(card==848||card==798)return false;
 }
 for(int i=0;i<SzDuel_GetDeckCount(AI_SIDE);++i) {
  unsigned card=SzDuel_InqDeck(AI_SIDE,i);
  if(card==848||card==798)return false;
 }
 return true;
}
static bool campaign_ai_darkness_active(void) {
 /* TaLogic007_IsActiveMode checks both sides for afflicted units and control.
  * The native turn has one spellbind/curse counter. */
 unsigned afflicted=0,owned=0,opposed=0;
 for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<11;++slot) {
  const tutorial_unit_t *u=&t.units[side][slot];
  if(!u->active)continue;
  bool ours=(side^((u->flags&2u)!=0))==AI_SIDE;
  afflicted+=tutorial_unit_bind(u)||!ours;owned+=ours;opposed+=!ours;
 }
 return afflicted<4&&opposed<2&&owned>=4;
}
static unsigned campaign_ai_richard_line(void) {
 static const u8 columns[]={3,4,2,5,1};
 unsigned row=2;
 for(unsigned slot=1;slot<=5;++slot) {
  const tutorial_unit_t *u=&t.units[AI_SIDE][slot];
  if(u->active&&u->z>row)row=u->z;
 }
 for(unsigned i=0;i<sizeof(columns);++i)
  if(!at(columns[i],row)&&t.terrain[row*7+columns[i]]<8)return row*7+columns[i];
 return AI_NO_CELL;
}
static unsigned campaign_ai_mako_line(unsigned from) {
 /* TaLogic014_GetLine uses side 1's summon preferences 0, 3 and 4. */
 static const int offsets[][2]={{0,1},{1,0},{-1,1}};
 const tutorial_unit_t *leader=&t.units[AI_SIDE][0];
 for(unsigned i=0;i<3;++i) {
  int x=leader->x+offsets[i][0],z=leader->z+offsets[i][1];
  if(!coord(x,z))continue;
  unsigned cell=z*7+x;
  if(t.terrain[cell]!=8&&t.terrain[cell]!=9&&(cell==from||!at(x,z)))return cell;
 }
 return AI_NO_CELL;
}
static bool campaign_ai_seto_active(void) {
 for(unsigned side=0;side<2;++side) {
  for(int i=0;i<SzDuel_GetGraveCount(side);++i) {
   unsigned card=SzDuel_InqGrave(side,i);
   if(card==2||card==837)return true;
  }
  for(unsigned slot=1;slot<=5;++slot) {
   const tutorial_unit_t *u=&t.units[side][slot];
   if(u->active&&u->card==2&&(side^((u->flags&2u)!=0))==AI_SIDE)return true;
  }
 }
 return false;
}
static campaign_ai_t campaign_ai_strategy(void) {
 campaign_ai_t ai={.id=SzDuel_GetPlayer(AI_SIDE),.aggressive=true};
 if(ai.id==AI_WEEVIL)ai.aggressive=campaign_ai_weevil_active();
 if(ai.id==AI_DARKNESS)ai.aggressive=campaign_ai_darkness_active();
 if(ai.id==AI_RICHARD)ai.aggressive=campaign_ai_richard_line()==AI_NO_CELL;
 if(ai.id==AI_MAKO)ai.aggressive=campaign_ai_mako_line(AI_NO_CELL)==AI_NO_CELL;
 if(ai.id==AI_SETO)ai.aggressive=campaign_ai_seto_active();
 return ai;
}
static unsigned campaign_ai_nearest(unsigned from,const u8 *cells,unsigned count) {
 unsigned best=AI_NO_CELL;
 int distance=49;
 for(unsigned i=0;i<count;++i) {
  unsigned c=cells[i];
  if(t.terrain[c]==8||(from!=c&&at(c%7,c/7)))continue;
  int cost=campaign_ai_distance(from,c);
  if(cost<distance) {distance=cost;best=c;}
 }
 return best;
}
static bool campaign_ai_lane_open(unsigned x,unsigned start,unsigned end,unsigned side) {
 for(unsigned z=start;z<=end;++z) {
  const tutorial_unit_t *u=at(x,z);
  if(u&&u->card<683&&campaign_ai_owner(u)==(int)side&&u!=&t.units[side][0])return false;
 }
 return true;
}
static unsigned campaign_ai_rex_lane(void) {
 for(unsigned i=0;i<sizeof(rex_columns);++i)
  if(campaign_ai_lane_open(rex_columns[i],1,5,AI_SIDE))return rex_columns[i];
 return AI_NO_CELL;
}
static unsigned campaign_ai_keith_entry(unsigned from) {
 unsigned best=AI_NO_CELL;
 int distance=49;
 for(unsigned i=0;i<4;++i) {
  unsigned lane=rex_columns[i],low=i<2?2:1,high=i<2?4:5;
  if(from%7==lane&&(i>=2||(from/7>=low&&from/7<=high)))return AI_NO_CELL;
  if(!campaign_ai_lane_open(lane,low,high,0))continue;
  const u8 endpoints[]={keith_entries[i],keith_exits[i]};
  unsigned point=campaign_ai_nearest(from,endpoints,2);
  if(point==AI_NO_CELL)continue;
  int cost=campaign_ai_distance(from,point);
  if(cost<distance) {distance=cost;best=point;}
 }
 return best;
}
static unsigned campaign_ai_ishtar_patrol(unsigned from) {
 for(unsigned i=0;i<sizeof(ishtar_patrol);++i) {
  unsigned a=ishtar_patrol[i],b=ishtar_patrol[(i+1)%sizeof(ishtar_patrol)];
  int distance=campaign_ai_distance(a,b);
  if(from!=b&&campaign_ai_distance(a,from)+campaign_ai_distance(from,b)==distance)return b;
 }
 return campaign_ai_nearest(from,ishtar_patrol,sizeof(ishtar_patrol));
}
static unsigned campaign_ai_wall_gap(void) {
 /* TaLogic008_GetWallEmpty: first opening within the odd wall rows. */
 for(unsigned z=1;z<7;z+=2)for(unsigned x=1;x<=5;++x)
  if(t.terrain[z*7+x]!=8)return z*7+x;
 if(t.terrain[5]!=8&&t.terrain[6]!=8)for(unsigned i=1;i<11;++i) {
  const tutorial_unit_t *u=&t.units[0][i];
  if(u->active&&u->z<3&&!(u->flags&2))return 6;
 }
 return AI_NO_CELL;
}
static unsigned campaign_ai_labyrinth_goal(unsigned from,unsigned attack) {
 /* TaLogic008_GetNextInvadePoint, the two flanks and the weak-unit detours. */
 unsigned x=from%7,z=from/7;
 unsigned next=AI_NO_CELL;
 if(z<=1||z==4||z==5) {
  if(x>=3||attack<1500)next=(z+(z%2?1:2))*7+(x>=3?6:0);
 } else if(x<3&&(z==2||z==3))next=28;
 else if(x>=3&&z==2&&attack<1500)next=34;
 return next;
}
static unsigned campaign_ai_attack(const tutorial_unit_t *u,unsigned cell) {
 const CardConstInfo *c=SzDuel_GetCardConstInfo(u->card);
 return duel_field_stat(c->apWithFlags&8191,duel_terrain_bonus(u->card,t.terrain[cell])+u->equip_bonus+u->stat_modifier+
     tutorial_leader_stat_bonus(campaign_ai_owner(u),u->card,cell%7,cell/7));
}
static unsigned campaign_ai_goal(campaign_ai_t ai,const tutorial_unit_t *u,bool *guard) {
 unsigned from=campaign_ai_cell(u),enemy=campaign_ai_cell(&t.units[0][0]);
 unsigned cell=AI_NO_CELL;
 if(ai.id==AI_WEEVIL&&!ai.aggressive) {
  cell=campaign_ai_nearest(from,weevil_guard,sizeof(weevil_guard));*guard=true;
 } else if(ai.id==AI_REX&&u->z<=1) {
  unsigned lane=campaign_ai_rex_lane();
  if(lane<7&&u->x!=lane)cell=7+lane;
 } else if(ai.id==AI_KEITH) {
  cell=campaign_ai_keith_entry(from);
 } else if(ai.id==AI_ISHTAR) {
  if(campaign_ai_attack(u,from)>=1500)cell=campaign_ai_ishtar_patrol(from);
  else {cell=campaign_ai_nearest(from,ishtar_guard,sizeof(ishtar_guard));*guard=true;}
 } else if(ai.id==AI_LABYRINTH) {
  cell=campaign_ai_labyrinth_goal(from,campaign_ai_attack(u,from));
 } else if(ai.id==AI_PEGASUS&&u->card==0xbd) {
  cell=campaign_ai_nearest(from,pegasus_guard,sizeof(pegasus_guard));*guard=true;
 } else if(ai.id==AI_RICHARD&&!ai.aggressive) {
  cell=campaign_ai_richard_line();*guard=true;
 } else if(ai.id==AI_MAKO&&!ai.aggressive) {
  cell=campaign_ai_mako_line(from);*guard=true;
 } else if(ai.id==AI_SETO&&!ai.aggressive) {
  cell=campaign_ai_nearest(from,ishtar_guard,sizeof(ishtar_guard));*guard=true;
 }
 return cell==AI_NO_CELL?(*guard?from:enemy):cell;
}

static bool campaign_ai_trap(unsigned card) {
 /* Only traps with a campaign trigger path are eligible to set. */
 return card==805||card==808||card==809||card==817||card==827||card==828;
}
static bool campaign_ai_special_spell(campaign_ai_t ai,unsigned card) {
 unsigned owner,entry;
 if(ai.id==AI_NECROMANCER&&card==685)
  return campaign_reborn_target(AI_SIDE,2400,&owner,&entry);
 if(ai.id==AI_SETO&&card==685&&ai.aggressive)
  return campaign_reborn_target(AI_SIDE,3000,&owner,&entry);
 if(ai.id==AI_SETO&&card==691)return !ai.aggressive;
 if(ai.id==AI_DARKNESS&&card==694)return !ai.aggressive;
 if(ai.id==AI_LABYRINTH&&(card==697||card==698))return campaign_ai_wall_gap()!=AI_NO_CELL;
 if(ai.id==AI_PEGASUS&&card==695)return true;
 return ritual_result(card)!=CARD_NONE&&ritual_materials(AI_SIDE,card);
}
static int campaign_ai_hand_value(campaign_ai_t ai,unsigned card) {
 const CardConstInfo *info=SzDuel_GetCardConstInfo(card);
 if(card<683) {
  unsigned attack=info->apWithFlags&8191,defense=info->dpWithFlags&8191;
  int value=1000+(ai.id==AI_WEEVIL&&!ai.aggressive?2*defense+attack:2*attack+defense);
  if(ai.id==AI_NECROMANCER&&card==108)return 16000;
  if(ai.id==AI_KEITH&&card==0x202)return 16000;
  if(ai.id==AI_SETO&&!ai.aggressive&&(info->kind&31)==0)value+=1200;
  if(ai.id==AI_LABYRINTH&&(info->kind>>5)==0) {
   unsigned effect=duel_monster_effects[card][1][0]>>8;
   if(effect>=8&&effect<=10)value+=300;
  }
  return value;
 }
 if(campaign_ai_special_spell(ai,card))return 17000;
 if(campaign_ai_trap(card)) {
  if(ai.id==AI_DARKNESS&&!ai.aggressive&&campaign_ai_slot_count(6)<2)return 16300;
  if(ai.id==AI_MANAWYDDAN)return 16500;
  return 850;
 }
 if(campaign_ai_cast(card))return 800;
 return -1;
}
static campaign_play_t campaign_ai_hand(campaign_ai_t ai) {
 campaign_play_t best={.first=AI_NO_HAND,.second=AI_NO_HAND,.card=CARD_NONE,.value=-1};
 unsigned cards[AI_NO_HAND],count=SzDuel_GetHandCount(AI_SIDE);
 unsigned power=SzDuel_GetSummonPower(AI_SIDE),monsters=campaign_ai_slot_count(1),magic=campaign_ai_slot_count(6);
 for(unsigned i=0;i<count;++i) {
  unsigned card=SzDuel_InqHand(AI_SIDE,i)&4095;
  const CardConstInfo *info=SzDuel_GetCardConstInfo(card);
  cards[i]=info&&tutorial_summon_cost(AI_SIDE,card)<=power?card:CARD_NONE;
 }
 for(unsigned i=0;i<count;++i) {
  unsigned card=cards[i];
  if(!tutorial_card_available(card)||(card<683?monsters==5:magic==5))continue;
  int value=campaign_ai_hand_value(ai,card);
  if(value>best.value)best=(campaign_play_t){i,AI_NO_HAND,card,value};
  if(card>=683||SzDuel_GetGraveCount(AI_SIDE)>=120)continue;
  for(unsigned j=0;j<count;++j) {
   if(j==i||cards[j]==CARD_NONE)continue;
   unsigned result=cards[j]<683?teaching_fusion(card,cards[j]):CARD_NONE;
   int combined=-1;
   if(result!=CARD_NONE&&tutorial_card_available(result)&&SzDuel_GetGraveCount(AI_SIDE)<=118) {
    combined=campaign_ai_hand_value(ai,result);
    if(ai.id==AI_ISHTAR&&result==538)combined=18000;
   } else if(teaching_equip(card,cards[j])) {
    unsigned evolution=campaign_equip_evolution(card,cards[j]);
    if(evolution!=CARD_NONE&&SzDuel_GetGraveCount(AI_SIDE)>118)continue;
    result=evolution==CARD_NONE?card:evolution;
    combined=evolution==CARD_NONE?value+1500:campaign_ai_hand_value(ai,result);
    if(ai.id==AI_KEITH&&cards[j]==799)combined=18000;
    if(ai.id==AI_WEEVIL&&cards[j]==798&&!ai.aggressive)combined=18000;
   }
   if(combined>best.value)best=(campaign_play_t){i,j,result,combined};
  }
 }
 return best;
}

static bool campaign_ai_choose_square(campaign_ai_t ai,unsigned card,unsigned *x,unsigned *z) {
 const tutorial_unit_t *leader=&t.units[AI_SIDE][0],*enemy=&t.units[0][0];
 unsigned aim=campaign_ai_cell(enemy);
 bool trap=campaign_ai_trap(card);
 if(ai.id==AI_LABYRINTH&&(card==697||card==698))aim=campaign_ai_wall_gap();
 else if(ai.id==AI_REX&&card<683) {
  unsigned lane=campaign_ai_rex_lane();if(lane<7)aim=7+lane;
 } else if(ai.id==AI_PEGASUS&&(trap||card==0xbd)) {
  unsigned point=campaign_ai_nearest(campaign_ai_cell(leader),pegasus_guard,sizeof(pegasus_guard));
  if(point<49)aim=point;
 } else if(ai.id==AI_MAKO&&!ai.aggressive&&card<683) {
  aim=campaign_ai_mako_line(AI_NO_CELL);
 }
 int best=-1000;
 for(int row=leader->z-1;row<=(int)leader->z+1;++row)for(int col=leader->x-1;col<=(int)leader->x+1;++col) {
  if(!tutorial_summon_square(AI_SIDE,col,row)||at(col,row)||t.terrain[row*7+col]==9)continue;
  unsigned cell=row*7+col;
  int score=-2*campaign_ai_distance(cell,aim);
  if(card<683)score+=duel_terrain_bonus(card,t.terrain[cell])/100;
  if(trap&&(ai.id==AI_DARKNESS||ai.id==AI_WEEVIL)&&row>leader->z)score+=4;
  if(score>best) {best=score;*x=col;*z=row;}
 }
 return best>-1000;
}

static void campaign_ai_paths(unsigned distance[49],unsigned from,unsigned goal,bool walls) {
 static const int steps[4][2]={{0,-1},{-1,0},{1,0},{0,1}};
 unsigned queue[49],head=0,tail=0;
 bool occupied[49]={0};
 for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<11;++slot) {
  const tutorial_unit_t *u=&t.units[side][slot];
  if(u->active)occupied[campaign_ai_cell(u)]=true;
 }
 occupied[from]=false;
 for(unsigned i=0;i<49;++i)distance[i]=49;
 distance[goal]=0;queue[tail++]=goal;
 while(head<tail) {
  unsigned square=queue[head++];
  for(unsigned i=0;i<4;++i) {
   int x=(int)(square%7)+steps[i][0],z=(int)(square/7)+steps[i][1];
   if(!coord(x,z))continue;
   unsigned next=z*7+x;
   if(distance[next]==49&&!occupied[next]&&(walls||t.terrain[next]!=8)) {
    distance[next]=distance[square]+1;queue[tail++]=next;
   }
  }
 }
}
static bool campaign_ai_move(campaign_ai_t ai) {
 const tutorial_unit_t *enemy=&t.units[0][0],*leader=&t.units[AI_SIDE][0];
 unsigned slot=11,gx=0,gz=0;bool defend_here=false;int best=0;
 t.control=TUTORIAL_MOVE;
 for(unsigned i=0;i<6;++i) {
  const tutorial_unit_t *u=&t.units[AI_SIDE][i];
  if(!u->active||(u->flags&3)||tutorial_unit_bind(u))continue;
  if(!i&&(ai.id!=AI_DARKNESS||leader->z>=2))continue;
  unsigned from=campaign_ai_cell(u),dist[49],range=tutorial_unit_move_range(AI_SIDE,i);
  bool guard=false,walls=can_enter_labyrinth(u);
  unsigned aim=i?campaign_ai_goal(ai,u,&guard):campaign_ai_cell(enemy);
  campaign_ai_paths(dist,from,aim,walls);
  if(!guard&&(dist[from]==49||(!walls&&t.terrain[aim]==8)))
   campaign_ai_paths(dist,from,campaign_ai_cell(enemy),walls);
  t.selected_unit=i;t.origin_x=u->x;t.origin_z=u->z;
  if(guard&&from==aim&&!(u->flags&8)&&best<12) {
   best=12;slot=i;gx=u->x;gz=u->z;defend_here=true;
  }
  for(int z=(int)u->z-(int)range;z<=(int)u->z+(int)range;++z)
   for(int x=(int)u->x-(int)range;x<=(int)u->x+(int)range;++x) {
    if((x==u->x&&z==u->z)||!tutorial_move_square(x,z))continue;
    const tutorial_unit_t *target=at(x,z);
    unsigned cell=z*7+x;
    int score;
    if(target) {
     if(!i||campaign_ai_owner(target)!=0)continue;
     if(target==enemy)score=10000;
     else if((target->flags&4)&&target->card<683) {
      if(t.terrain[cell]==9)continue;
      const CardConstInfo *defender=SzDuel_GetCardConstInfo(target->card);
      bool defending=target->flags&8;
      unsigned strength=duel_field_stat((defending?defender->dpWithFlags:defender->apWithFlags)&8191,
         duel_terrain_bonus(target->card,t.terrain[cell])+target->equip_bonus+target->stat_modifier);
      unsigned attack=campaign_ai_attack(u,cell);
      if(attack<strength||(attack==strength&&defending))continue;
      score=2000+(int)(attack-strength)/10;
     } else score=ai.aggressive?1500:750;
    } else {
     if(t.terrain[cell]==9)continue;
     int gain=(int)dist[from]-(int)dist[cell];
     if(gain<=0)continue;
     score=gain*(i?45:15)+(int)campaign_ai_attack(u,cell)/400;
    }
    if(score>best) {best=score;slot=i;gx=x;gz=z;defend_here=false;}
   }
 }
 if(slot==11) {t.control=TUTORIAL_BOARD;return false;}
 tutorial_unit_t *u=&t.units[AI_SIDE][slot];
 t.selected_unit=slot;t.origin_x=u->x;t.origin_z=u->z;
 if(!move_cursor(AI_SIDE,gx,gz,6)) {t.control=TUTORIAL_BOARD;return false;}
 if(defend_here)control(DOTR_DEFENSE);
 return true;
}

static bool campaign_ai_open_spell(campaign_ai_t ai) {
 for(unsigned i=6;i<11;++i) {
  const tutorial_unit_t *u=&t.units[AI_SIDE][i];
  if(!u->active||(u->flags&3)||tutorial_unit_bind(u))continue;
  unsigned ritual=ritual_result(u->card);
  if(ritual!=CARD_NONE&&ritual_materials(AI_SIDE,u->card)&&begin_ritual(AI_SIDE,i,ritual))return true;
  if(ai.id==AI_NECROMANCER&&u->card==685&&begin_campaign_reborn(AI_SIDE,i,2400))return true;
  if(ai.id==AI_SETO&&u->card==685&&ai.aggressive&&begin_campaign_reborn(AI_SIDE,i,3000))return true;
  if(campaign_ai_special_spell(ai,u->card)||campaign_ai_cast(u->card)) {
   unsigned gap=campaign_ai_wall_gap();
   if(ai.id==AI_LABYRINTH&&(u->card==697||u->card==698)&&gap<49&&gap!=campaign_ai_cell(u)) {
    unsigned distance[49],from=campaign_ai_cell(u);
    if(at(gap%7,gap/7))continue;
    campaign_ai_paths(distance,from,gap,false);
    for(int z=u->z-1;z<=(int)u->z+1;++z)for(int x=u->x-1;x<=(int)u->x+1;++x) {
     if(!coord(x,z)||abs(x-u->x)+abs(z-u->z)!=1||at(x,z))continue;
     unsigned cell=z*7+x;
     if(distance[cell]>=distance[from]||t.terrain[cell]>=8)continue;
     t.origin_x=u->x;t.origin_z=u->z;
     begin_board_move(AI_SIDE,i,x,z,false);return true;
    }
    continue;
   }
   if(begin_spell(AI_SIDE,i))return true;
  }
 }
 return false;
}

static void campaign_ai_step(void) {
 campaign_ai_t ai=campaign_ai_strategy();
 const tutorial_unit_t *leader=&t.units[AI_SIDE][0];
 if(t.control==TUTORIAL_SUMMON_SQUARE) {
  unsigned x,z;
  campaign_play_t play=campaign_ai_hand(ai);
  /* The first visit draws the hand. An empty hand is therefore expected. */
  if(campaign_ai_choose_square(ai,play.card,&x,&z)) {
   move_cursor(AI_SIDE,x,z,6);
   if(control(DOTR_CONFIRM))return;
  }
  control(DOTR_CANCEL);SzDuel_SetHandPhase(AI_SIDE,0);return;
 }
 if(t.control==TUTORIAL_HAND) {
  campaign_play_t play=campaign_ai_hand(ai);
  if(play.first!=AI_NO_HAND) {
   unsigned x,z;
   if(campaign_ai_choose_square(ai,play.card,&x,&z)) {
    move_cursor(AI_SIDE,x,z,6);
    t.hand_slot=play.first;
    if(play.second!=AI_NO_HAND&&(!SzDuel_SetHandTag(AI_SIDE,play.first,1)||
       !SzDuel_SetHandTag(AI_SIDE,play.second,2)))SzDuel_ClearHandTag(AI_SIDE);
    if(control(DOTR_CONFIRM))return;
   }
  }
  SzDuel_ClearHandTag(AI_SIDE);
  control(DOTR_CANCEL);control(DOTR_CANCEL);SzDuel_SetHandPhase(AI_SIDE,0);return;
 }
 if(t.control==TUTORIAL_PLACE||t.control==TUTORIAL_MOVE) {
  if(!control(DOTR_CONFIRM)) {
   if(t.control==TUTORIAL_MOVE) {
    t.units[AI_SIDE][t.selected_unit].flags|=1;
    control(DOTR_CANCEL);
   } else {
    SzDuel_ClearHandTag(AI_SIDE);
    control(DOTR_CANCEL);control(DOTR_CANCEL);control(DOTR_CANCEL);
    SzDuel_SetHandPhase(AI_SIDE,0);
   }
  }
  return;
 }
 if(t.control!=TUTORIAL_BOARD)return;
 if(campaign_ai_open_spell(ai))return;
 unsigned x,z;
 if(SzDuel_InqHandPhase(AI_SIDE)&&campaign_ai_choose_square(ai,CARD_NONE,&x,&z)) {
  move_cursor(AI_SIDE,leader->x,leader->z,6);
  if(control(DOTR_SUMMON))return;
 }
 if(campaign_ai_move(ai))return;
 end_turn();
}
