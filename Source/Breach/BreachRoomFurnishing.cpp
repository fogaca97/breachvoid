#include "BreachRoomFurnishing.h"

namespace BreachRoomFurnishing
{
namespace
{
    using E = EForm;
    const FLinearColor Metal(.105f,.141f,.151f), Frame(.07f,.09f,.098f), Zinc(.29f,.325f,.32f);
    const FLinearColor Olive(.245f,.258f,.19f), Amber(.50f,.34f,.12f), Signal(.25f,.54f,.45f);
    const FLinearColor Fabric(.30f,.35f,.31f), Paper(.54f,.50f,.39f);
    constexpr E Rooms[][3] = {
        {E::Workstation,E::Briefing,E::Reception}, {E::Briefing,E::Table,E::Console}, {E::Reception,E::Lounge,E::Console},
        {E::Pallet,E::Rack,E::CargoVehicle}, {E::Bunk,E::Bed,E::Locker}, {E::Lounge,E::Bench,E::Cafeteria},
        {E::Cafeteria,E::Galley,E::Table}, {E::Booth,E::Wash,E::Decon}, {E::Locker,E::Decon,E::Bench},
        {E::Console,E::Briefing,E::Reception}, {E::Machine,E::Workstation,E::PumpTrain}, {E::Bed,E::Surgery,E::Wash},
        {E::Lab,E::SampleVault,E::AssemblyLine}, {E::Rack,E::PowerTrain,E::Console}, {E::Vacant,E::Pallet,E::Bench},
        {E::Containment,E::SampleVault,E::Console}, {E::Decon,E::Wash,E::Booth}, {E::Rack,E::CoolingTrain,E::Console},
        {E::AssemblyLine,E::Machine,E::CargoVehicle}, {E::PowerTrain,E::CoolingTrain,E::PumpTrain},
        {E::CargoVehicle,E::Pallet,E::AssemblyLine}, {E::Surgery,E::Lab,E::Bed}, {E::Morgue,E::Surgery,E::Wash},
        {E::Galley,E::Wash,E::Market}, {E::Market,E::Lounge,E::Cafeteria},
    };

    using Piece = FImportedPiece;
    const Piece Bunks[] = {
        {TEXT("/Game/Bedroom_Demo/Meshes/Retro_Bedroom_Bed"), {-34,0,39}, {195,92,78}},
        {TEXT("/Game/Bedroom_Demo/Meshes/Retro_Bedroom_BlueCase"), {92,12,24}, {44,48,48}},
    };
    const Piece Dining[] = {
        {TEXT("/Game/MessHall_Demo/Meshes/CR_MessHall_table_small_square"), {0,0,40}, {108,96,80}},
        {TEXT("/Game/MessHall_Demo/Meshes/CR_MessHall_bench_short"), {0,-78,23}, {113,36,46}},
        {TEXT("/Game/MessHall_Demo/Meshes/CR_MessHall_bench_short"), {0,78,23}, {113,36,46},180},
        {TEXT("/Game/MessHall_Demo/Meshes/CR_MessHall_tray_large"), {28,12,81.5}, {32,25,3},9,false},
    };
    const Piece Research[] = {
        {TEXT("/Game/Laboratory_2_Demo/Meshes/CR_Lab2_Desk_01"), {0,0,43}, {173,74,86}},
        {TEXT("/Game/Laboratory_2_Demo/Meshes/CR_Lab2_Stool"), {-34,-62,24}, {42,42,48}},
        {TEXT("/Game/Laboratory_2_Demo/Meshes/CR_Lab2_Microscope"), {48,5,101}, {29,24,30},-10,false},
        {TEXT("/Game/Laboratory_2_Demo/Meshes/CR_Lab2_Notebook"), {-33,-5,87.5}, {22,17,3},12,false},
    };
    const Piece Isolation[] = {
        {TEXT("/Game/Laboratory_2_Demo/Meshes/CR_Lab2_Capsule_01"), {-53,3,109}, {114,105,218}},
        {TEXT("/Game/Laboratory_1_Demo/Meshes/Retro_laboratory_Analyzer_DoubleScreen"), {70,-2,60}, {108,64,120}},
    };
    const Piece Medical[] = {
        {TEXT("/Game/Laboratory_1_Demo/Meshes/Retro_laboratory_Medical_Bed_Compact_2"), {-34,0,46}, {192,83,92}},
        {TEXT("/Game/StationRoom_Demo/Meshes/CR_Table_Small_2"), {103,8,38}, {57,57,76}},
    };
    const Piece Recreation[] = {
        {TEXT("/Game/RecreationRoom_Demo/Meshes/CRR_ArcadeMachine_02"), {-54,0,84}, {71,78,168}},
        {TEXT("/Game/RecreationRoom_Demo/Meshes/CRR_SideTable_01"), {38,0,27}, {60,58,54}},
        {TEXT("/Game/RecreationRoom_Demo/Meshes/CRR_PizzaBox_Open_Full_01"), {38,0,57}, {31,30,6},-8,false},
    };
    const Piece Power[] = {
        {TEXT("/Game/ReactorRoom_Demo/Meshes/CRM_Reactor_Generator"), {-51,0,54}, {158,103,108}},
        {TEXT("/Game/ReactorRoom_Demo/Meshes/CRM_Reactor_UtilityCabinet_02"), {80,10,79}, {64,62,158}},
    };
    const Piece Hangar[] = {
        {TEXT("/Game/HangarRoom_Demo/Meshes/Retro_Hangar_Fuel_Unit"), {-34,0,77}, {94,64,154}},
        {TEXT("/Game/HangarRoom_Demo/Meshes/Retro_Hangar_Gas_Cylinder_1"), {40,6,64}, {32,32,128}},
    };
}

TConstArrayView<FImportedPiece> ImportedSet(int32 Room,EForm Form,bool bIsland)
{
    if (Room==4 && (Form==E::Bed || Form==E::Bunk)) { return Bunks; }
    if (Room==6 && (Form==E::Table || Form==E::Cafeteria)) { return Dining; }
    if (Room==12 && Form==E::Lab) { return Research; }
    if (Room==15 && (Form==E::Containment || Form==E::SampleVault)) { return Isolation; }
    if ((Room==11 || Room==21) && (Form==E::Bed || Form==E::Surgery)) { return Medical; }
    if (!bIsland && (Room==5 || Room==24) && (Form==E::Lounge || Form==E::Bench)) { return Recreation; }
    if (Room==19 && (Form==E::PowerTrain || Form==E::Machine)) { return Power; }
    if (!bIsland && Room==20 && (Form==E::CargoVehicle || Form==E::AssemblyLine)) { return Hangar; }
    return {};
}

FRoomFurniture ForRoom(int32 Room,int32 Variant)
{
    if (Room==12)
    {
        constexpr FRoomFurniture Labs[] = {
            {E::Lab,E::Bed,true}, {E::Lab,E::Containment,false}, {E::Wash,E::Lab,false},
            {E::SampleVault,E::Lab,true}, {E::Containment,E::Console,false},
            {E::AssemblyLine,E::Lab,true}, {E::SampleVault,E::Rack,false}
        };
        return Labs[Variant];
    }
    if (Room==19)
    {
        constexpr FRoomFurniture Plants[] = {
            {E::PowerTrain,E::Console,true}, {E::CoolingTrain,E::Rack,false},
            {E::PumpTrain,E::Workstation,false}, {E::PowerTrain,E::Machine,true},
            {E::CoolingTrain,E::SampleVault,false}
        };
        return Plants[Variant];
    }
    constexpr E Essentials[] = {E::Workstation,E::Briefing,E::Reception,E::Pallet,E::Bunk,E::Lounge,E::Cafeteria,
        E::Booth,E::Locker,E::Console,E::Workstation,E::Bed,E::Lab,E::Rack,E::Vacant,E::Containment,E::Decon,
        E::Rack,E::AssemblyLine,E::PowerTrain,E::CargoVehicle,E::Surgery,E::Morgue,E::Galley,E::Lounge};
    if (Room==7 || Room==8 || Room==11 || Room==13 || Room==16 || Room==22 || Room==23)
    {
        const E Main=Rooms[Room][Variant];
        return {Main,Main==Essentials[Room] ? Rooms[Room][(Variant+1)%3] : Essentials[Room],false};
    }
    const E Main=Room==19 ? Rooms[Room][Variant] : Essentials[Room];
    const E Accent=Rooms[Room][Variant];
    return {Main,Accent==Main ? Rooms[Room][(Variant+1)%3] : Accent,
        Room!=7 && Room!=8 && Room!=14 && Room!=23};
}

FVector Footprint(EForm Kind)
{
    static const FVector Sizes[] = {
        {148,68,127}, {188,76,134}, {202,82,104}, {94,70,202}, {122,100,113}, {145,93,159},
        {114,75,128}, {166,84,225}, {177,86,82}, {156,72,106}, {104,57,180}, {158,65,84},
        {238,182,128}, {154,92,196}, {151,74,179},
        {222,100,139},{246,150,202},{166,78,149},{212,89,163},{181,93,107},{210,156,92},
        {214,112,195},{400,174,214},{388,154,217},{362,157,212},{372,135,188},{364,173,183},
        {208,103,163},{112,72,71},{195,94,221},
    };
    return Sizes[static_cast<uint8>(Kind)];
}

void Place(EForm Kind, int32 Room, const FVector2D& Center, double Yaw, int32 Degradation, int32 Seed,
    BreachArchitectureKit::FPlace Draw,BreachArchitectureKit::FPlaceOriented Oriented)
{
    using namespace BreachArchitectureKit;
    const FVector2D X(FMath::Cos(Yaw), FMath::Sin(Yaw)), Y(-X.Y,X.X);
    const FVector Size = Footprint(Kind);
    const double W = Size.X, D = Size.Y, H = Size.Z;
    const double Front = -D*.5;
    FRandomStream Random(Seed);
    const bool bAbandoned = Degradation >= 2 && Random.RandRange(0, 4) < Degradation;
    const FLinearColor Paint = FLinearColor::LerpUsingHSV(Kind == E::Lab || Kind == E::Decon ? Fabric : Metal,
        Olive, Random.FRandRange(.02f,.20f)) * (Degradation >= 3 ? .72f : 1.f);
    const auto Piece = [&](double A, double B, double Z, const FVector& Dim, FLinearColor Color,
        const TCHAR* Mesh = Chamfer, double Angle = 0.)
    {
        Draw(Mesh, FVector(Center + X*A + Y*B,Z), Dim, Yaw+Angle, Color);
    };
    const auto Screen = [&](double A, double B, double Support, bool bOn)
    {
        Piece(A,B,Support+4,{27,17,8},Frame);
        Piece(A,B,Support+24,{40,13,31},Frame);
        Piece(A,B-7,Support+25,{32,2,22},bOn ? FLinearColor(.11f,.38f,.31f) : Metal,bOn ? Lens : SmallDetail);
        if (bAbandoned && bOn) { Piece(A,B-8.5,Support+27,{23,1,3},FLinearColor(.64f,.12f,.07f),Lens); }
    };
    const auto Monitor = [&](double A,double B,double Support)
    {
        Screen(A,B,Support,!bAbandoned);
        if (bAbandoned) { return; }
        const FLinearColor Pulse(.42f,.76f,.38f);
        Piece(A-9,B-8.1,Support+24,{9,1,1.5},Pulse,Lens);
        Piece(A-3,B-8.1,Support+26,{5,1,1.5},Pulse,Lens,-.01);
        Piece(A,B-8.1,Support+28,{1.6,1,10},Pulse,Lens);
        Piece(A+4,B-8.1,Support+22,{7,1,1.5},Pulse,Lens);
        Piece(A+11,B-8.1,Support+24,{7,1,1.5},Pulse,Lens);
    };
    const auto Counter = [&](double Top, bool bCabinet)
    {
        const double Depth=Kind==E::Briefing ? 80. : D;
        Piece(0,0,Top-4,{W,Depth,8},Zinc);
        for (double Side : {-1.,1.})
        {
            Piece(Side*(W*.5-13),0,(Top-8)*.5,{bCabinet ? 25. : 9.,Depth-10,Top-8},Paint);
        }
    };
    const auto Link = [&](FVector A,FVector B,double Diameter,FLinearColor Tint)
    {
        const auto World=[&](const FVector& P) { return FVector(Center+X*P.X+Y*P.Y,P.Z); };
        const FVector From=World(A), To=World(B);
        Oriented(TEXT("/Engine/BasicShapes/Cylinder"),(From+To)*.5,
            FVector(Diameter,Diameter,FVector::Distance(From,To)+Diameter*.14),
            FRotationMatrix::MakeFromZ(To-From).ToQuat(),Tint);
    };
    const auto Seat = [&](double A,double B,double Z,FLinearColor Cover)
    {
        Piece(A,B,Z-7,{48,47,15},Cover);
        Piece(A,B+21,Z+15,{46,8,44},Cover);
        for (double Leg : {-17.,17.})
        {
            Piece(A+Leg,B,(Z-14)*.5,{5,37,Z-14},Frame);
        }
    };
    const auto Sink = [&](double A,double B,double Top)
    {
        Piece(A,B,Top+2,{52,39,5},Frame);
        Piece(A,B,Top+4,{43,29,3},Zinc);
        Piece(A,B+16,Top+13,{5,5,19},Zinc);
        Piece(A,B+8,Top+22,{5,19,5},Zinc);
    };

    switch (Kind)
    {
        case E::Reception:
        case E::Market:
            Counter(95,true);
            Piece(0,Front+8,53,{W-14,12,101},Metal);
            Piece(0,Front+1,67,{W-26,4,10},Amber);
            Screen(-W*.25,D*.22,95,!bAbandoned);
            for (int32 I=0; I<3; ++I) { Piece(21+I*19,12,102,{16,18,14},I%2 ? Paper : Olive); }
            if (Kind==E::Market)
            {
                Piece(0,D*.36,133,{W-15,26,6},Zinc);
                Piece(0,D*.47,132,{W-17,6,59},Frame);
            }
            break;
        case E::Booth:
        case E::Wash:
            if (Kind==E::Booth)
            {
                for (double Wall : {-W*.48,0.,W*.48}) { Piece(Wall,3,100,{5,D-5,193},Metal); }
                for (double Bay : {-W*.25,W*.25})
                {
                    Piece(Bay,26,19,{27,35,38},Zinc);
                    Piece(Bay,20,42,{39,56,12},Fabric);
                    Piece(Bay,17,48,{24,35,3},Frame);
                    Piece(Bay,49,69,{32,18,54},Zinc);
                    Link({Bay,51,7},{Bay,52,65},5,Zinc);
                }
            }
            else
            {
                Counter(92,true);
                for (double Slot : {-42.,42.}) { Sink(Slot,-4,92); }
                Piece(0,32,123,{W-12,4,42},Metal);
                Piece(0,29,124,{W-24,2,35},Zinc);
                Piece(W*.39,-5,106,{11,12,21},Fabric);
            }
            break;
        case E::Bunk:
            for (double Z : {47.,132.})
            {
                Piece(0,0,Z,{W-11,D-10,9},Frame);
                Piece(0,0,Z+9,{W-20,D-17,13},Fabric);
                Piece(-W*.33,0,Z+19,{35,D*.69,8},Zinc);
                Piece(W*.19,2,Z+17,{62,D-18,4},Olive);
            }
            for (double Side : {-1.,1.})
            {
                for (double Back : {-1.,1.}) { Piece(Side*(W*.48-2),Back*(D*.5-5),78,{7,7,156},Metal); }
            }
            for (int32 Step=0; Step<5; ++Step) { Piece(W*.37,Front+3,27+Step*24,{30,8,4},Zinc); }
            break;
        case E::Lounge:
            Piece(0,0,21,{W,D,39},Frame);
            for (int32 I=-1; I<=1; ++I) { Piece(I*W*.31,-8,45,{W*.29,61,14},Fabric); }
            Piece(0,27,71,{W-9,23,61},Fabric);
            for (double End : {-1.,1.}) { Piece(End*(W*.5-8),-2,53,{15,D-5,26},Olive); }
            break;
        case E::Cafeteria:
            Piece(0,0,82,{W,62,8},Zinc);
            for (double Side : {-1.,1.})
            {
                Piece(0,Side*55,45,{W-13,32,8},Fabric);
                Piece(Side*W*.35,0,39,{9,D-19,77},Frame);
                Piece(Side*W*.27,Side*14,88,{31,23,4},Olive);
                Piece(Side*W*.23,Side*14,92,{9,9,8},Paper,SmallDetail);
            }
            break;
        case E::Surgery:
            Piece(0,0,81,{W-35,68,13},Fabric);
            Piece(0,0,38,{71,42,74},Frame);
            Piece(-W*.34,26,33,{48,48,66},Metal);
            Monitor(-W*.34,26,66);
            Link({W*.37,35,10},{W*.37,35,157},9,Metal);
            Link({W*.37,35,156},{19,16,179},9,Zinc);
            Piece(13,13,178,{56,41,12},Frame);
            Piece(13,13,170,{49,36,6},FLinearColor(.56f,.68f,.64f),Lens);
            break;
        case E::PowerTrain: case E::CoolingTrain: case E::PumpTrain: case E::AssemblyLine:
        {
            const bool bConveyor=Kind==E::AssemblyLine;
            const FLinearColor Coating=Kind==E::CoolingTrain ? FLinearColor(.16f,.25f,.29f) :
                Kind==E::PumpTrain ? FLinearColor(.27f,.17f,.09f) : Olive;
            Piece(0,0,10,{W,D,20},Frame);
            for (double Side : {-1.,1.})
            {
                const double End=Side*(W*.5-47.);
                Piece(End,0,44,{89,D-20,57},Metal);
                Piece(End,0,97,{82,D-32,48},Coating);
                for (int32 Fin=-3; Fin<=3; ++Fin) { Piece(End+Fin*8,-D*.5+14,94,{3,9,37},Zinc); }
                Piece(End,D*.26,140,{39,38,40},Frame);
                Piece(End,D*.26-19,143,{23,4,14},Signal,Lens);
            }
            if (bConveyor)
            {
                Piece(0,0,65,{W-118,D-46,14},Metal);
                for (int32 Roll=-6; Roll<=6; ++Roll) { Piece(Roll*17,0,74,{8,D-53,5},Zinc); }
                Link({34,40,62},{52,37,119},16,Coating);
                Link({52,37,119},{17,17,151},12,Zinc);
                Link({17,17,151},{-15,2,111},9,Coating);
                Piece(-19,2,110,{18,14,12},Frame);
            }
            else
            {
                for (double Back : {-1.,1.})
                {
                    const double B=Back*D*.24, Z=Back<0 ? 121. : 167.;
                    const double A=W*.5-47.;
                    Link({-A,B,115},{-A,B,Z},18,Coating);
                    Link({-A,B,Z},{A,B,Z},18,Zinc);
                    Link({A,B,Z},{A,B,115},18,Coating);
                    Piece(A*.32,B,Z,{10,27,27},Metal);
                    Piece(0,B,Z+13,{23,23,7},Amber);
                }
                const double Walk=D*.5-28;
                Piece(0,Walk,32,{W-111,53,7},Frame);
                for (int32 Step=-8; Step<=8; ++Step)
                {
                    Piece(Step*13,Walk,36,{4,50,3},Zinc);
                }
                for (double Side : {-1.,1.})
                {
                    Piece(Side*(W*.5-23),Walk,5,{25,51,10},Frame);
                    Piece(Side*(W*.5-42),Walk,11,{20,51,22},Frame);
                    Piece(Side*(W*.5-61),Walk+22,72,{4,5,73},Zinc);
                }
                Piece(0,Walk+22,105,{W-123,5,5},Zinc);
            }
            break;
        }
        case E::CargoVehicle:
            if (Room!=20 || Random.RandRange(0,2)==0)
            {
                Piece(-50,0,43,{178,119,51},Amber);
                Piece(-71,0,77,{93,108,22},Paint);
                Seat(6,5,102,Fabric);
                for (double Side : {-1.,1.})
                {
                    for (double Axle : {-104.,28.})
                    {
                        Link({Axle,Side*49,31},{Axle,Side*70,31},53,Frame);
                    }
                    Piece(66,Side*33,94,{9,11,149},Frame);
                    Piece(119,Side*28,16,{106,11,9},Zinc);
                    Link({65,Side*51,65},{65,Side*51,141},7,Metal);
                }
                Piece(66,0,161,{14,83,9},Metal);
                Piece(66,0,49,{13,82,22},Paint);
                Piece(-128,0,102,{13,33,7},Amber,Lens);
                break;
            }
            Piece(-42,0,57,{W-84,D-21,65},Olive);
            Piece(W*.31,0,107,{W*.28,D-22,110},Metal);
            Piece(W*.32,0,132,{W*.27,D-26,37},Frame);
            Piece(W*.455,0,135,{5,D-39,27},Zinc);
            for (double Side : {-1.,1.})
            {
                for (double FrontBack : {-1.,1.})
                {
                    const double A=FrontBack*W*.30;
                    Link({A,Side*(D*.5-26.),35},{A,Side*(D*.5-4.),35},62,Frame);
                }
                Piece(W*.46,Side*(D*.5-29),83,{12,16,8},Amber,Lens);
            }
            break;
        case E::Vacant:
            Piece(0,D*.4,50,{20,4,19},Metal);
            Piece(0,D*.42,27,{4,4,43},Frame);
            Piece(W*.27,-15,1.6,{38,25,2.9},Paper,SmallDetail,.21);
            break;
        case E::SampleVault:
            Piece(0,0,16,{W,D,31},Frame);
            Piece(0,0,H-15,{W,D-7,30},Metal);
            for (int32 Slot=-1; Slot<=1; ++Slot)
            {
                const double A=Slot*W*.32;
                Piece(A,0,120,{W*.28,D-7,171},FLinearColor(.45f,.57f,.58f),Glazing);
                Link({A,10,38},{A,10,117+Slot*9.},26,Olive);
                Piece(A,1,173,{W*.27,51,19},Frame);
                Piece(A,Front+4,31,{31,5,6},Signal,Lens);
            }
            break;
        case E::Workstation:
        case E::Briefing:
        case E::Lab:
        case E::Table:
        case E::Galley:
        {
            const double Top = Kind == E::Galley ? 91. : 82.;
            const bool bLaboratory = Kind == E::Lab;
            Counter(Top, bLaboratory || Kind == E::Galley);
            if (Kind == E::Workstation || Kind == E::Lab || Kind == E::Briefing)
            {
                Screen(-W*.22,Kind==E::Briefing ? 14. : D*.19,Top,!bAbandoned || Degradation == 2);
            }
            if (Kind==E::Workstation || Kind==E::Briefing)
            {
                Piece(-W*.16,-11,Top+2,{29,13,3},Frame);
                Piece(W*.36,12,Top+5,{8,8,10},Fabric,SmallDetail);
            }
            if (bLaboratory)
            {
                Piece(38,3,Top+3,{32,25,6},Frame);
                Piece(46,11,Top+17,{7,10,28},Frame);
                Piece(36,11,Top+29,{24,12,8},Zinc);
                Piece(30,11,Top+23,{6,7,8},Frame);
                for (int32 Bottle=0; Bottle<3; ++Bottle)
                {
                    Piece(W*.34+Bottle*7,-15,Top+5,{5,5,10},Bottle%2 ? Fabric : Zinc,SmallDetail);
                    Piece(W*.34+Bottle*7,-15,Top+11,{4,4,2},Signal,SmallDetail);
                }
            }
            else if (Kind == E::Galley)
            {
                Piece(-37,0,Top+4,{52,57,8},Frame);
                Sink(41,3,Top);
                Piece(-36,16,Top+81,{66,48,12},Zinc);
                Piece(-36,28,Top+97,{19,17,32},Metal);
                for (double A : {-53.,-26.}) { Piece(A,8,Top+9,{17,17,4},Metal); }
            }
            else
            {
                Piece(21,4,Top+1,{20,26,1.5},Paper,SmallDetail,Random.FRandRange(-.35f,.35f));
                Piece(bAbandoned ? 53. : 44.,-19,Top+2,{10,15,4},Olive,SmallDetail,.16);
                if (Kind == E::Briefing)
                {
                    Screen(W*.28,14,Top,!bAbandoned);
                    for (double Chair : {-70.,0.,70.}) { Seat(Chair,66,52,Fabric); }
                    Piece(19,-12,Top+6,{37,27,12},Frame);
                    Piece(19,-27,Top+8,{14,4,8},Metal);
                    if (!bAbandoned) { Piece(19,-30,Top+8,{9,2,5},Signal,Lens); }
                    for (int32 Vent=0; Vent<3; ++Vent)
                    {
                        Piece(32,-15+Vent*5.,Top+12,{7,2,1},Zinc,SmallDetail);
                    }
                }
            }
            break;
        }
        case E::Bed:
        case E::Bench:
            Counter(Kind == E::Bed ? 63. : 46.,false);
            Piece(-5,0,Kind == E::Bed ? 70. : 51.,{W-25,D-12,Kind == E::Bed ? 14. : 10.},Fabric);
            Piece(-W*.5+7,0,H-20,{12,D-6,40},Paint);
            if (Kind == E::Bed)
            {
                Piece(-W*.32,0,82,{36,D*.68,10},Zinc);
                Piece(W*.20,bAbandoned ? 7 : 0,79,{65,D-22,4},Olive,Chamfer,bAbandoned ? .12 : 0.);
                if (Room==11 || Room==21)
                {
                    Piece(-W*.42,D*.32,118,{3,3,94},Zinc,SmallDetail);
                    Piece(-W*.42-7,D*.32,164,{17,3,4},Zinc,SmallDetail);
                    Piece(-W*.42-13,D*.32,154,{9,7,16},Fabric,SmallDetail);
                    Piece(-W*.42-13,D*.32,139,{1,1,14},Signal,SmallDetail);
                }
            }
            else
            {
                Piece(0,D*.40,H-16,{W-15,11,32},Paint);
                Piece(W*.33,0,59,{28,25,7},Olive,SmallDetail,.12);
            }
            break;
        case E::Pallet:
            for (double Slat : {-D*.33,0.,D*.33}) { Piece(0,Slat,7,{W,23,14},Olive); }
            for (double Side : {-1.,1.})
            {
                Piece(Side*W*.245,0,40,{W*.48,D-12,52},Paint);
                Piece(Side*W*.245,Front+9,44,{25,4,4},Amber,SmallDetail);
            }
            Piece(bAbandoned ? 18. : -20.,6,86,{58,59,40},Olive,Chamfer,bAbandoned ? .19 : .04);
            Piece(bAbandoned ? 18. : -20.,6,107,{52,54,4},Frame);
            break;
        case E::Rack:
        case E::Locker:
        case E::Morgue:
        {
            Piece(0,5,H*.5,{W,D-10,H},Paint);
            const int32 Tiers = Kind == E::Rack ? 6 : Kind == E::Morgue ? 3 : 2;
            for (int32 I=0; I<Tiers; ++I)
            {
                const double Z = H*(I+.5)/Tiers;
                const bool bOpen = bAbandoned && I==0;
                Piece(0,Front+(bOpen ? -7. : 5.),Z,{W-12,10,H/Tiers-5},I%2 ? Paint : Metal,
                    Chamfer,bOpen && Kind == E::Locker ? .22 : 0.);
                Piece(-W*.15,Front+(bOpen ? -7. : -1.),Z,{26,4,4},Zinc,SmallDetail);
                if (Kind == E::Rack)
                {
                    Piece(W*.31,Front-1,Z,{5,3,5},I%2 ? Amber : Signal,bAbandoned ? SmallDetail : Lens);
                }
            }
            if (Kind == E::Rack)
            {
                Piece(W*.41,Front+5,H*.46,{4,5,H*.83},Frame,SmallDetail);
                Piece(W*.24,Front+5,H*.87,{W*.33,5,4},Frame,SmallDetail);
                Piece(0,0,H-4,{W-18,D-11,6},Zinc);
            }
            else if (Kind==E::Locker && bAbandoned)
            {
                Piece(-31,D*.27,12,{29,17,23},Olive);
                Piece(21,D*.29,7,{35,29,9},Fabric);
            }
            break;
        }
        case E::Decon:
        {
            for (double Side : {-1.,1.})
            {
                Piece(Side*(W*.5-15),0,H*.48,{29,D,H*.95},Metal);
                Piece(Side*(W*.5-17),Front+1,H*.61,{12,4,26},Zinc);
                Piece(Side*(W*.5-23),0,H-39,{8,D*.58,8},Fabric);
                for (double Nozzle : {-19.,19.})
                {
                    Piece(Side*(W*.5-34),Nozzle,H-65,{7,9,9},Zinc);
                }
            }
            Piece(0,0,H-11,{W,D,22},Frame);
            Piece(0,0,H-22,{W-47,22,6},Signal,Lens);
            Piece(0,0,1.,{W-54,D-9,1.7},Frame,FloorJoint);
            for (int32 Grate=-4; Grate<=4; ++Grate)
            {
                Piece(Grate*11,0,2.1,{4,D-18,.7},Zinc,FloorJoint);
            }
            break;
        }
        case E::Machine:
        case E::Console:
        case E::Containment:
        {
            Piece(0,0,8,{W,D,16},Frame);
            Piece(0,3,H*.46,{W-15,D-9,H*.88},Paint);
            for (double Side : {-1.,1.})
            {
                Piece(Side*(W*.5-10),Front+13,H*.53,{13,23,H*.9},Frame);
            }
            if (Kind == E::Console)
            {
                Piece(0,-10,H-37,{W-18,D-17,11},Zinc);
                Screen(4,5,H-31,!bAbandoned);
            }
            else
            {
                Piece(0,Front+3,H*.61,{W*.58,11,H*.49},Frame);
                for (int32 Slot=-2; Slot<=2; ++Slot)
                {
                    Piece(0,Front-3,H*.66+Slot*12,{W*.43,5,Kind == E::Containment ? 5. : 3.},
                        Metal,SmallDetail);
                }
                Piece(W*.26,Front-6,H*.84,{11,4,7},bAbandoned ? Amber : Signal,Lens);
                if (Kind == E::Machine)
                {
                    Piece(-W*.31,4,H-18,{18,19,39},Zinc);
                    Piece(-W*.24,4,H-2,{41,19,13},Zinc);
                }
            }
            break;
        }
    }
}
}
