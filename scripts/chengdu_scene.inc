std::array<Lamp,20> warm={{
    {136,105,99,.32,74},{127,246,96,.35,77},{119,418,90,.34,70},
    {121,627,98,.30,80},{273,442,107,.32,85},{277,660,94,.32,68},
    {407,170,103,.36,81},{505,170,103,.36,81},{601,171,103,.36,81},{701,171,103,.36,81},
    {407,268,103,.32,80},{505,268,103,.32,80},{601,268,103,.32,80},{701,268,103,.32,80},
    {892,265,104,.37,83},{979,267,104,.37,83},{980,96,98,.24,73},
    {458,600,90,.28,86},{700,475,124,.23,180},{946,586,125,.24,175}
}};

void stationery(double x,double y,double top) {
    box(x-1.2,y-10,top+2,x+1.2,y+10,top+14,screen,.8);
    box(x-2.1,y-2,top,x+2.1,y+2,top+3.1,metal,.4);
    box(x-8,y-7,top,x-4,y+7,top+.55,dark,.22);
}

void workstation(double x,double y) {
    const auto start = objects.size();
    workbench(0,0);
    for (auto index = start; index < objects.size(); ++index) {
        auto& object = objects[index];
        object.b.lo = multiply(object.b.lo,{42./79.,57./107.,.81})+V{x,y,0};
        object.b.hi = multiply(object.b.hi,{42./79.,57./107.,.81})+V{x,y,0};
        object.bevel *= .65;
    }
}

void make_floor() {
    box(-5000,-5000,-58,5000,5000,-41,ground,.8);
    box(42,40,-41,1098,750,-35,slabSide,2);
    // The descending stair has a real opening in the floor slab.
    box(42,40,-35,1098,557,0,hall,1.25);
    box(42,557,-35,392,679,0,hall,1.25);
    box(527,557,-35,1098,679,0,hall,1.25);
    box(42,679,-35,1098,750,0,hall,1.25);

    box(59,58,0,269,149,.32,tile,.06);
    box(59,160,0,198,332,.32,carpet,.06);
    box(59,344,0,198,500,.32,tile,.06);
    box(59,512,0,198,733,.32,carpet,.06);
    box(209,581,0,350,734,.32,carpet,.06);
    box(284,59,0,781,337,.30,carpet,.06);
    box(781,59,0,1080,337,.29,tile,.06);
    box(917,59,0,1080,132,.33,hall,.06);
    // Gray porcelain paving distinguishes the unassigned space from the working floor.
    box(365,353,0,1098,480,.30,tile,.06);
    box(564,480,0,1098,750,.30,tile,.06);
}

void make_envelope() {
    constexpr double top = 49, left = 50, exterior = 16, height = 87;
    for (auto span : std::array<std::array<double,2>,5>{{
             {42,74},{155,371},{437,465},{534,559},{616,1098}}})
        wx(span[0],span[1],top,exterior,height);
    for (auto span : std::array<std::array<double,2>,4>{{
             {74,155},{371,437},{465,534},{559,616}}})
        window(span[0],span[1],top,true);

    for (auto span : std::array<std::array<double,2>,7>{{
             {40,75},{124,175},{228,257},{308,352},{414,539},{612,633},{709,750}}})
        wy(span[0],span[1],left,exterior,height);
    for (auto span : std::array<std::array<double,2>,6>{{
             {75,124},{175,228},{257,308},{352,414},{539,612},{633,709}}})
        window(span[0],span[1],left,false);

    // Preserve the bottom window locations as sills on the cut edge.
    for (auto span : std::array<std::array<double,2>,2>{{{84,181},{243,315}}}) {
        seamx(span[0],span[1],740);
        seamx(span[0],span[1],744);
    }
}

void make_partitions() {
    // Left-hand rooms and their door openings.
    wx(50,224,153,10,58);
    wx(259,275,153,10,58);
    wy(49,153,275,10,67);
    openDoor(228,153,30,false,-1);

    wy(153,171,203,10,59);
    wy(200,338,203,10,59);
    wx(50,203,338,10,55);
    openDoor(203,199,27,true,-1);

    wy(338,455,203,10,55);
    wy(484,506,203,10,55);
    wx(50,203,506,10,52);
    openDoor(203,483,27,true,-1);

    wy(506,517,203,10,59);
    wy(546,742,203,10,56);
    openDoor(203,544,27,true,-1);

    // Reception, double door, table room and stair enclosure.
    wx(358,1089,345,12,55);
    wy(345,372,358,13,56);
    wy(428,742,358,13,51);
    wx(203,211,575,11,49);
    wx(239,358,575,11,49);
    openDoor(236,575,24,false,1);
    openDoor(359,376,25,true,1);
    openDoor(359,425,25,true,1);

    wx(358,390,486,12,44);
    wx(455,557,486,12,44);
    wy(486,742,557,12,39);
    // Small enclosure at the upper-right, entered from its west side.
    wy(49,84,917,10,63);
    wy(123,138,917,10,60);
    wx(917,1089,138,10,56);
    openDoor(917,86,34,true,1);
}

void make_stairs() {
    constexpr int steps = 10;
    constexpr double start = 557, length = 122;
    const double tread = length/steps;
    for (int index = 0; index < steps; ++index) {
        double y = start + index*tread;
        double top = -3.15 * index - .15;
        for (auto span : std::array<std::array<double,2>,2>{{{392,459},{461,527}}}) {
            box(span[0],y,-35,span[1],y+tread,top,oakDark,.44);
            box(span[0],y,top-.45,span[1],y+tread-.06,top+.15,oak,.29);
        }
        box(459,y,-34,461,y+tread,top+2.5,metal,.36);
    }
}

void make_furniture() {
    cabinet(93,105,187,138,3,41,false);
    tabletop(105,215,150,282,29);
    chair(89,249,3,true);
    stationery(133,248,32.6);

    cabinet(66,353,98,404,2,36,false);
    tabletop(96,421,143,465,28);
    chair(85,438,3);
    chair(153,439,1);
    chair(120,411,0);
    chair(120,476,2);

    tabletop(98,547,144,614,30);
    chair(81,577,3,true);
    stationery(127,580,33.6);
    cabinet(92,691,160,716,3,34,true);
    meeting(257,637,307,692,true);

    for (double y : {136.,241.})
        for (double x : {387.,480.,576.,672.})
            workstation(x,y);
    for (double x : {869.,959.})
        workstation(x,240);
    cabinet(764,60,801,197,2,34,false);
}

void create_scene() {
    make_floor();
    make_envelope();
    make_partitions();
    make_stairs();
    make_furniture();
}
