#include "BreachFacilityStructures.h"

namespace BreachFacilityStructures
{
namespace
{
    const FLinearColor Steel(.155f,.18f,.183f), Brace(.085f,.105f,.113f), Plate(.26f,.29f,.294f);
    const FLinearColor Gold(.52f,.367f,.091f), Clinical(.37f,.45f,.415f), Indicator(.23f,.49f,.425f);
    constexpr TCHAR Cylinder[] = TEXT("/Engine/BasicShapes/Cylinder");
}

EStructure Select(int32 Room,int32 Variant,int32 Ceiling)
{
    if (Ceiling>=530 && Variant!=2 && (Room==19 || Room==20 || Room==21)) { return EStructure::ServiceMezzanine; }
    if (Variant==0 && (Room==10 || Room==14 || Room==18)) { return EStructure::TechnicalRoom; }
    if (Variant==1 && (Room==12 || Room==13 || Room==16 || Room==22)) { return EStructure::ClinicalRoom; }
    if (Variant==2 && (Room==8 || Room==9 || Room==17)) { return EStructure::WetRoom; }
    return EStructure::None;
}

void Build(EStructure Kind,const FVector2D& Center,double Yaw,bool bRender,
    BreachArchitectureKit::FPlaceOriented Draw,BreachArchitectureKit::FCollision Collide)
{
    using namespace BreachArchitectureKit;
    const FVector2D X(FMath::Cos(Yaw),FMath::Sin(Yaw)), Y(-X.Y,X.X);
    const FQuat Heading(FVector::UpVector,Yaw);
    const auto World=[&](FVector P) { return FVector(Center+X*P.X+Y*P.Y,P.Z); };
    const auto Piece=[&](FVector P,FVector Size,FLinearColor Color,bool bSolid=false,const TCHAR* Mesh=Chamfer)
    {
        const FVector Position=World(P);
        if (bRender) { Draw(Mesh,Position,Size,Heading,Color); }
        if (bSolid) { Collide(Position,Size,Heading); }
    };
    const auto Beam=[&](FVector Start,FVector End,FVector2D Section,FLinearColor Color,bool bSolid=false,
        const TCHAR* Mesh=Chamfer)
    {
        const FVector From=World(Start),To=World(End);
        const FQuat Rotation=FRotationMatrix::MakeFromZY(To-From,FVector(Y,0)).ToQuat();
        const FVector Position=(From+To)*.5, Size(Section.X,Section.Y,FVector::Distance(From,To)+1.5);
        if (bRender) { Draw(Mesh,Position,Size,Rotation,Color); }
        if (bSolid) { Collide(Position,Size,Rotation); }
    };

    if (Kind==EStructure::ServiceMezzanine)
    {
        constexpr double Height=238., HalfDeck=151., StartDeck=-15., EndDeck=463.;
        Piece({224,0,Height-9},{EndDeck-StartDeck,HalfDeck*2,18},Plate,true);
        Piece({224,0,Height-22},{EndDeck-StartDeck,HalfDeck*2,10},Brace);
        for (double Side : {-1.,1.})
        {
            for (double A : {6.,435.})
            {
                Piece({A,Side*132.,104},{17,18,208},Brace,true);
                Piece({A,Side*132.,5},{32,36,10},Steel,true);
            }
            Beam({25,Side*132.,172},{185,Side*132.,218},{10,13},Steel);
            Beam({414,Side*132.,171},{270,Side*132.,218},{10,13},Steel);
            for (double A : {-9.,97.,206.,316.,462.})
            {
                Piece({A,Side*146.,Height+55},{6,7,110},Steel,true);
            }
            Piece({225,Side*146,Height+104},{478,9,8},Gold);
            Piece({225,Side*146,Height+51},{478,8,6},Steel);
            Collide(World(FVector(225,Side*146,Height+54)),FVector(478,7,108),Heading);
            Piece({225,Side*146,Height+10},{478,8,18},Steel);
            Piece({StartDeck,Side*117,Height+2},{14,6,4},Gold);
        }
        Piece({459,0,Height+105},{8,294,8},Gold);
        Piece({459,0,Height+53},{7,294,6},Steel);
        Collide(World(FVector(459,0,Height+53)),FVector(7,294,106),Heading);

        const FVector From=World(FVector(-465,0,0)), To=World(FVector(StartDeck,0,Height));
        const FQuat Ramp=FRotationMatrix::MakeFromXY(To-From,FVector(Y,0)).ToQuat();
        const FVector RampSize(FVector::Distance(From,To),148,12);
        const FVector RampCenter=(From+To)*.5-Ramp.GetAxisZ()*6;
        Collide(RampCenter,RampSize,Ramp);
        if (bRender) { Draw(Chamfer,RampCenter,RampSize,Ramp,Steel); }
        for (int32 Step=1; Step<=16; ++Step)
        {
            const double T=Step/17.;
            Piece({FMath::Lerp(-465.,StartDeck,T),0,Height*T-2},{23,141,6},Step%4 ? Plate : Gold);
        }
        for (double Side : {-1.,1.})
        {
            for (double T : {0.,.25,.50,.75,1.})
            {
                Piece({FMath::Lerp(-460.,StartDeck,T),Side*72,Height*T+49},{6,6,102},Steel,true);
            }
            Beam({-460,Side*72,101},{StartDeck,Side*72,Height+101},{7,8},Gold);
            Collide((From+To)*.5+FVector(Y,0)*(Side*72)+FVector(0,0,49),
                FVector(RampSize.X,7,102),Ramp);
            Piece({-14,Side*111,Height+53},{7,69,7},Steel);
            Piece({-14,Side*111,Height+104},{7,69,8},Gold);
            Collide(World(FVector(-14,Side*111,Height+54)),FVector(7,69,108),Heading);
        }
        for (int32 I=0; I<5; ++I)
        {
            Piece({38+I*73.,0,Height+.8},{31,162,1.5},Steel,false,FloorJoint);
        }
        Piece({405,104,Height+47},{68,53,94},Brace,true);
        Piece({397,94,Height+96},{36,18,10},Plate);
        Piece({397,82,Height+99},{29,4,6},Indicator,false,Lens);
        return;
    }

    const bool bWet=Kind==EStructure::WetRoom, bClinical=Kind==EStructure::ClinicalRoom;
    const FLinearColor WallColor=bWet || bClinical ? Clinical : Steel;
    constexpr double RoomHeight=246, HalfX=184, HalfY=119, AccessHalf=79;
    Piece({0,HalfY,RoomHeight*.5},{HalfX*2+13,13,RoomHeight},WallColor,true);
    for (double Side : {-1.,1.})
    {
        if (bWet) { Piece({Side*HalfX,0,RoomHeight*.5},{12,HalfY*2,RoomHeight},WallColor,true); }
        else
        {
            Piece({Side*HalfX,0,47},{13,HalfY*2,94},WallColor,true);
            Piece({Side*HalfX,0,158},{9,HalfY*2,128},FLinearColor(.53f,.68f,.66f),true,Glazing);
            Piece({Side*HalfX,0,235},{18,HalfY*2,24},Steel,true);
        }
        Piece({Side*((HalfX+AccessHalf)*.5),-HalfY,RoomHeight*.5},
            {HalfX-AccessHalf,14,RoomHeight},WallColor,true);
        Piece({Side*(AccessHalf+4),-HalfY,RoomHeight*.5},{8,21,RoomHeight},Steel,true);
        Piece({Side*(HalfX-5),-HalfY,RoomHeight*.5},{16,21,RoomHeight},Brace,true);
    }
    Piece({0,-HalfY,RoomHeight-14},{2*AccessHalf,23,28},Steel,true);
    Piece({0,-HalfY-13,RoomHeight-12},{75,4,7},Indicator,false,Lens);
    Piece({0,-HalfY,1.0},{2*AccessHalf,14,1.4},Gold,false,FloorJoint);
    Piece({0,34,RoomHeight-3},{HalfX*2,13,15},Brace);
    Piece({0,34,RoomHeight-4},{155,34,9},Steel);
    Piece({0,34,RoomHeight-9},{134,22,5},FLinearColor(.65f,.73f,.69f),false,Lens);
    if (bWet)
    {
        Piece({-119,62,46},{91,64,93},WallColor,true);
        Piece({-119,59,96},{82,56,6},Brace);
        Piece({-119,83,108},{6,8,25},Plate);
        Piece({-119,74,119},{6,20,5},Plate);
        Piece({101,77,40},{103,65,80},Steel,true);
        Beam({116,108,80},{116,108,154},{6,6},Plate,false,Cylinder);
        Piece({112,94,155},{25,33,5},Plate);
        Piece({104,64,.9},{53,42,1.4},Brace,false,FloorJoint);
        for (int32 Bar=-2; Bar<=2; ++Bar) { Piece({104+Bar*9.,64,1.7},{4,31,.7},Plate,false,FloorJoint); }
    }
    else
    {
        Piece({-106,71,41},{97,64,82},Steel,true);
        Piece({-106,71,87},{102,68,9},Plate);
        Piece({-93,78,104},{38,28,27},Brace);
        Piece({-94,62,106},{29,4,13},Indicator,false,Lens);
        Piece({72,76,75},{144,66,150},WallColor,true);
        for (double A : {28.,75.,122.})
        {
            Piece({A,40,84},{40,7,119},bClinical ? Clinical : Brace);
            Piece({A+9,34,91},{6,5,29},Plate);
            Piece({A,36,133},{12,4,5},Indicator,false,Lens);
        }
        Beam({-109,110,95},{-109,110,216},{9,9},Steel,false,Cylinder);
        Beam({-109,110,216},{104,110,216},{9,9},Steel,false,Cylinder);
        Beam({104,110,216},{104,110,142},{9,9},Steel,false,Cylinder);
    }
}
}
