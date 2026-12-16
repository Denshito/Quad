#include "QuadFootStepComponent.h"
#include "QuadDeckComponent.h"
#include "QuadFootInteractionComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
    TAutoConsoleVariable<int32> PoseDebug(TEXT("quad.Pose.Debug"),0,TEXT("1: draw leg reserves, input, pose and obstruction"));
    TAutoConsoleVariable<int32> PoseDump(TEXT("quad.Pose.Dump"),0,TEXT("Change this number to save recent frames in Saved/QuadPose"));
    TAutoConsoleVariable<float> PoseRoom(TEXT("quad.Pose.Travel"),10.f,TEXT("Required travel after lifting, cm"));
    TAutoConsoleVariable<float> PoseBudget(TEXT("quad.Pose.SearchMs"),2.f,TEXT("Per frame recovery search time, ms"));
    constexpr double Reserve = .065;
    double Travel() { return FMath::Clamp(PoseRoom.GetValueOnGameThread(),1.f,50.f); }
    FTransform Increment(const FTransform& Base,int Dir,double Cm,double Degrees)
    {
        FTransform Result=Base;
        const FVector Axis=Base.GetUnitAxis(Dir/4==0 ? EAxis::X : Dir/4==1 ? EAxis::Y : EAxis::Z);
        const double Sign=Dir%2 ? -1. : 1.;
        if (Dir%4<2) Result.AddToTranslation(Axis*(Sign*Cm));
        else Result.SetRotation((FQuat(Axis,FMath::DegreesToRadians(Sign*Degrees))*Base.GetRotation()).GetNormalized());
        return Result;
    }
}

FTransform UQuadFootStepComponent::FootTarget(int32 Id) const
{
    FTransform Foot;
    FVector Point,Normal;
    float Weight;
    bool Selected;
    GetLegPose(Id,Foot,Point,Normal,Weight,Selected);
    return Foot;
}

bool UQuadFootStepComponent::BodyPath(const FTransform& From,const FTransform& To,float MinBend,float MaxBend,FHitResult* Blocked) const
{
    const FVector Pelvis=Mesh->GetSkeletalMeshAsset() ? Mesh->GetSocketTransform(TEXT("Pelvis"),RTS_Component).GetLocation() : FVector::ZeroVector;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(QuadPoseTravel),false,GetOwner());
    const int Samples=FMath::Max(1,FMath::CeilToInt(FMath::Max(FVector::Dist(From.GetLocation(),To.GetLocation())/2.,
        FMath::RadiansToDegrees(From.GetRotation().AngularDistance(To.GetRotation()))/1.5)));
    FTransform Prev=From;
    FVector Anchors[4];
    FReach Last[4];
    for (int i=0;i<Legs.Num();++i)
    {
        Anchors[i]=FootTarget(i).GetLocation();
        Last[i]=Measure(Legs[i],From,Anchors[i],MinBend,MaxBend);
    }
    for (int n=1;n<=Samples;++n)
    {
        FTransform Next;
        Next.Blend(From,To,double(n)/Samples);
        for (int i=0;i<Legs.Num();++i)
        {
            const FReach R=Measure(Legs[i],Next,Anchors[i],MinBend,MaxBend);
            if (!Last[i].Allows(R)) return false;
            Last[i]=R;
        }
        FHitResult Hit;
        if ((Deck && Deck->Blocked(Prev,Next,Hit)) ||
            GetWorld()->SweepSingleByChannel(Hit,Prev.TransformPosition(Pelvis),Next.TransformPosition(Pelvis),
                FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(35.f),Query))
        {
            if (Blocked) *Blocked=Hit;
            return false;
        }
        Prev=Next;
    }
    return true;
}

// Simulate a lift without changing any swing state, grip, or contact callback.
bool UQuadFootStepComponent::HasRoom(int32 Id,const FTransform& Pose,bool Air,FVector* Exit,float* Height) const
{
    const FLeg& Leg=Legs[Id];
    const FTransform Foot=FootTarget(Id);
    const FVector Start=Foot.TransformPosition(Leg.LocalSole);
    const FVector N=Leg.Normal.GetSafeNormal();
    const FVector Offset=Start-Foot.GetLocation();
    FVector In=FVector::VectorPlaneProject(Pose.TransformPosition(Leg.HipLocal)-Start,N).GetSafeNormal();
    if (In.IsNearlyZero()) { FVector V; N.FindBestAxisVectors(In,V); }
    auto Segment=[&](const FVector& A,const FVector& B)
    {
        const int Count=FMath::Max(1,FMath::CeilToInt(FVector::Dist(A,B)/2.));
        for (int j=Count;j>=1;--j)
            if (!IsReachable(Leg,Pose,FMath::Lerp(A,B,double(j)/Count)-Offset,Plan.MinBend,Plan.MaxBend)) return false;
        return CanMoveSole(A,B,N);
    };
    float Previous=-1;
    for (float H : {Plan.Clearance,15.f,8.f})
    {
        H=Air ? 0.f : FMath::Min(H,Plan.Clearance);
        if (H==Previous) continue;
        Previous=H;
        const FVector Top=Start+N*H;
        if (!Air && !Segment(Start,Top)) continue;
        for (int d : {0,1,7,2,6,3,5,4})
        {
            const FVector End=Top+In.RotateAngleAxis(45.*d,N)*Travel();
            if (!Segment(Top,End)) continue;
            if (Exit) *Exit=Top;
            if (Height) *Height=H;
            return true;
        }
    }
    return false;
}

bool UQuadFootStepComponent::PreserveOptions(const FTransform& From,const FTransform& To,int32 Except) const
{
    for (int i=0;i<4;++i)
    {
        if (i==Except || (bFootAirborne && ActiveLegID==i) ||
            (OtherSwing.bFootAirborne && OtherSwing.ActiveLegID==i)) continue;
        if (!HasRoom(i,To,false) && HasRoom(i,From,false)) return false;
    }
    return true;
}

void UQuadFootStepComponent::PredictFeet(float Dt,float Speed)
{
    Plan.Start=FPlatformTime::Seconds();
    Plan.Time+=Dt;
    Plan.Ready=true;
    Plan.Block=FHitResult();
    Plan.Reason.Reset();
    const FTransform Body=Mesh->GetComponentTransform();
    for (int i=0;i<4;++i)
    {
        Plan.Before[i]=FootTarget(i).GetLocation();
        Plan.Intent[i]=Plan.Filtered[i]=FVector::ZeroVector;
    }
    // Both sides read the same body and contacts before either is advanced.
    for (int Side=0;Side<2;++Side)
    {
        if (Side) SwapDualState();
        if (Phase==EQuadFootPhase::Aiming && Legs.IsValidIndex(ActiveLegID))
            Plan.Intent[ActiveLegID]=GetAimVelocity(LiftNormal,Speed);
        if (Side) SwapDualState();
    }
    for (int i=0;i<4;++i)
    {
        FVector V=Plan.Intent[i];
        if (V.IsNearlyZero()) continue;
        const FVector P=Plan.Before[i];
        const FLeg& Leg=Legs[i];
        auto Margin=[&](FVector Delta){return Measure(Leg,Body,P+Delta,Plan.MinBend,Plan.MaxBend).Margin;};
        const double M=Margin(FVector::ZeroVector);
        const FVector Look=V*FMath::Clamp(double(Dt)*4.,.08,.16);
        const double Future=Margin(Look);
        Plan.Limited[i]=Future<(Plan.Limited[i] ? Reserve+.015 : Reserve) && Future<M;
        if (Plan.Limited[i])
        {
            // Project only the component driving the critical joint toward its stop.
            FVector G;
            for (int a=0;a<3;++a)
            {
                FVector D=FVector::ZeroVector;
                D[a]=.2;
                G[a]=Margin(D)-Margin(-D);
            }
            G=FVector::VectorPlaneProject(G,Leg.Normal).GetSafeNormal();
            const double Into=FMath::Min(0.,V.Dot(G));
            V-=G*Into*(1.-FMath::SmoothStep(0.,Reserve,M));
            Plan.Reason=FString::Printf(TEXT("L%d joint reserve"),i);
        }
        // Shorten a step at the limit; do not discard its entire frame.
        const double Seconds=FMath::Min(.2,double(Dt));
        if (Margin(V*Seconds)<0 && M>=0)
        {
            double Lo=0,Hi=1;
            for (int j=0;j<7;++j)
            {
                const double Mid=(Lo+Hi)*.5;
                if (Margin(V*(Seconds*Mid))>=0) Lo=Mid;
                else Hi=Mid;
            }
            V*=Lo;
        }
        Plan.Filtered[i]=V;
    }
    FRecovery& R=Plan.Recovery;
    if (R.Leg!=INDEX_NONE)
    {
        const bool Left=ActiveLegID==R.Leg;
        const bool Held=Left ? DualSelectorHeld[0] : OtherSwing.ActiveLegID==R.Leg && DualSelectorHeld[1];
        const FVector V=Plan.Intent[R.Leg];
        const EQuadFootPhase OwnerPhase=Left ? Phase : OtherSwing.Phase;
        if (!Held || OwnerPhase!=(R.Air ? EQuadFootPhase::Aiming : EQuadFootPhase::Raising) || (R.Air && !V.IsNearlyZero() && V.GetSafeNormal().Dot(R.Intent)<.7))
            R=FRecovery();
        else if (R.Air) Plan.Filtered[R.Leg]=FVector::ZeroVector;
    }
}

void UQuadFootStepComponent::StartRecovery(int32 Leg,bool Air)
{
    // Let the other selector use the planner while a failed route is cooling down.
    if (Plan.Recovery.Leg!=INDEX_NONE)
    {
        if (Plan.Recovery.Retry<=Plan.Time || Plan.Recovery.Leg==Leg) return;
        Plan.Recovery=FRecovery();
    }
    Plan.Recovery.Started=Plan.Time;
    Plan.Recovery.Leg=Leg;
    Plan.Recovery.Air=Air;
    Plan.Recovery.Intent=Plan.Intent[Leg].GetSafeNormal();
    Plan.Settled=false;
    Plan.Suggested=INDEX_NONE;
}

void UQuadFootStepComponent::CoordinatePose(float Dt)
{
    const FTransform Current=Mesh->GetComponentTransform();
    bool Idle=Phase==EQuadFootPhase::Planted && OtherSwing.Phase==EQuadFootPhase::Planted;
    FVector Points[4];
    int Worst=INDEX_NONE;
    for (int i=0;i<4;++i)
    {
        Points[i]=FootTarget(i).GetLocation();
        const FVector V=Plan.Intent[i];
        const double Progress=(Points[i]-Plan.Before[i]).Dot(V);
        const bool Climbing=(Points[i]-Plan.Before[i]).Dot(Legs[i].Normal)>.01;
        const bool Blocked=!Climbing && !V.IsNearlyZero() && Progress<.12*Dt*V.SizeSquared();
        Plan.Stalled[i]=Blocked ? Plan.Stalled[i]+Dt : 0.f;
        const bool Selected=(i==ActiveLegID && DualSelectorHeld[0] && Phase==EQuadFootPhase::Aiming)
            || (i==OtherSwing.ActiveLegID && DualSelectorHeld[1] && OtherSwing.Phase==EQuadFootPhase::Aiming);
        if (Selected && Plan.Stalled[i]>.15f && (Worst<0 || Plan.Stalled[i]>Plan.Stalled[Worst])) Worst=i;
        Idle &= Points[i].Equals(Plan.Before[i],.001) && V.IsNearlyZero();
    }
    if (Worst>=0) StartRecovery(Worst,true);
    if (!Idle || !Plan.Result.Equals(Current,.001)) Plan.Settled=false;
    Plan.Result=Current;
    if (Plan.Recovery.Leg!=INDEX_NONE)
    {
        Plan.Quiet=0;
        SearchRecovery(Current,Dt);
    }
    else if (!Plan.Settled)
    {
        const FTransform Terrain=FollowTerrain(Current,Dt);
        // Minimize the largest deficit before the sum so one stick cannot consume
        // the entire shared range. A short prediction starts moving the cabin early.
        auto Score=[&](const FTransform& B)
        {
            double Peak=0,Sum=0;
            for (int i=0;i<4;++i)
            {
                const FLeg& L=Legs[i];
                auto Risk=[&](FVector P)
                {
                    const double M=Measure(L,B,P,Plan.MinBend,Plan.MaxBend).Margin;
                    return FMath::Max(0.,Reserve-M);
                };
                double Loss=Risk(Points[i]);
                if (!Plan.Intent[i].IsNearlyZero())
                    Loss=FMath::Max(Loss,Risk(Points[i]+Plan.Intent[i]*.1));
                else if (Idle || (ActiveLegID!=i && OtherSwing.ActiveLegID!=i))
                    Loss=FMath::Max(Loss,Risk(Points[i]+L.Normal*FMath::Min(8.f,Plan.Clearance)));
                Peak=FMath::Max(Peak,Loss);
                Sum+=Loss*Loss;
            }
            const double Error=FVector::DistSquared(B.GetLocation(),Terrain.GetLocation())
                + FMath::Square(100.*B.GetRotation().AngularDistance(Terrain.GetRotation()));
            return 4.*Peak+Sum+Error*.00015;
        };
        double Best=Score(Current);
        auto Try=[&](const FTransform& Candidate)
        {
            const double Value=Score(Candidate);
            if (Value+1.e-7>=Best) return;
            if (!BodyPath(Current,Candidate,Plan.MinBend,Plan.MaxBend,&Plan.Block)) return;
            if (!PreserveOptions(Current,Candidate))
            {
                Plan.Reason=TEXT("support lift reserve");
                return;
            }
            Best=Value;
            Plan.Result=Candidate;
        };
        Try(Terrain);
        const double Step=FMath::Min(.04,double(Dt));
        if (Best>1.e-7)
        {
            for (int D=0;D<12;++D) Try(Increment(Current,D,Step*110.,Step*40.));
            const FTransform Seed=Plan.Result;
            for (int D=0;D<12;++D) Try(Increment(Seed,D,Step*33.,Step*12.));
        }
        Plan.Quiet=Idle && Plan.Result.Equals(Current,.0001) ? Plan.Quiet+Dt : 0;
        Plan.Settled=Plan.Quiet>.18f;
    }
    TracePose(Dt);
}

bool UQuadFootStepComponent::SearchRecovery(const FTransform& Current,float Dt)
{
    FRecovery& R=Plan.Recovery;
    const int Id=R.Leg;
    const FLeg& Leg=Legs[Id];
    const FTransform Foot=FootTarget(Id);
    const FVector Point=Foot.GetLocation();
    auto Reach=[&](const FTransform& B,FVector P)
    {
        return Measure(Leg,B,P,Plan.MinBend,Plan.MaxBend);
    };
    auto Goal=[&](const FTransform& B)
    {
        if (!Reach(B,Point).Valid) return false;
        if (!R.Air) return HasRoom(Id,B,false);
        const FVector Sole=Foot.TransformPosition(Leg.LocalSole);
        const FVector Move=R.Intent*Travel();
        for (int j=1;j<=FMath::CeilToInt(Travel()/2.);++j)
            if (!Reach(B,Point+R.Intent*FMath::Min(Travel(),j*2.)).Valid) return false;
        return CanMoveSole(Sole,Sole+Move,Leg.Normal);
    };
    auto Safe=[&](const FTransform& A,const FTransform& B)
    {
        return BodyPath(A,B,Plan.MinBend,Plan.MaxBend,&Plan.Block) && PreserveOptions(A,B,Id);
    };
    Plan.Reason=FString::Printf(TEXT("L%d planning"),Id);
    if (Goal(Current))
    {
        Plan.Stalled[Id]=0;
        R=FRecovery();
        return true;
    }
    if (R.Retry>Plan.Time)
    {
        Plan.Reason=Plan.Suggested<0 ? TEXT("No safe route") : FString::Printf(TEXT("L%d blocked; try L%d"),Id,Plan.Suggested);
        return false;
    }
    if (R.Nodes.IsEmpty()) R.Nodes.Add(FNode{Current});
    const double End=FPlatformTime::Seconds()+.001*FMath::Clamp(PoseBudget.GetValueOnGameThread(),.1f,5.f);
    // Bounded best-first search. Keep the frontier across frames. Only execute
    // after a complete chain to a usable foot position has been checked.
    for (int Count=0;R.Path.IsEmpty() && Count<32 && FPlatformTime::Seconds()<End;++Count)
    {
        int Best=INDEX_NONE;
        for (int i=0;i<R.Nodes.Num();++i)
        {
            const FNode& N=R.Nodes[i];
            if (N.Direction<12 && N.Depth<5 && (Best<0 || N.Cost<R.Nodes[Best].Cost)) Best=i;
        }
        if (Best<0 || R.Nodes.Num()>=112)
        {
            Plan.Suggested=INDEX_NONE;
            double Margin=-DBL_MAX;
            for (int i=0;i<4;++i)
            {
                if (i==Id || i==ActiveLegID || i==OtherSwing.ActiveLegID) continue;
                const FReach M=Measure(Legs[i],Current,FootTarget(i).GetLocation(),Plan.MinBend,Plan.MaxBend);
                if (M.Valid && M.Margin>Margin && HasRoom(i,Current,false))
                {
                    Plan.Suggested=i;
                    Margin=M.Margin;
                }
            }
            Plan.Reason=Plan.Suggested<0 ? TEXT("No safe route") :
                FString::Printf(TEXT("L%d blocked; try L%d"),Id,Plan.Suggested);
            if (GEngine) GEngine->AddOnScreenDebugMessage(73142,1.f,FColor::Yellow,Plan.Reason);
            R.Nodes.Reset();
            R.Retry=Plan.Time+.6;
            return false;
        }
        const int Order[]={8,9,0,1,4,5,2,3,6,7,10,11};
        const FNode Parent=R.Nodes[Best];
        const int D=Order[R.Nodes[Best].Direction++];
        const FTransform B=Increment(Parent.Body,D,12.,6.);
        if (R.Nodes.ContainsByPredicate([&](const FNode& N){return N.Body.Equals(B,.001);})) continue;
        if (!Safe(Parent.Body,B)) continue;
        if (Goal(B))
        {
            R.Path.Add(B);
            for (int j=Best;j>0;j=R.Nodes[j].Parent) R.Path.Insert(R.Nodes[j].Body,0);
            break;
        }
        const FVector Probe=Point+(R.Air ? R.Intent*Travel() : Leg.Normal*8.);
        double Cost=.014*(Parent.Depth+1)-FMath::Min(.12,Reach(B,Probe).Margin);
        for (int i=0;i<4;++i)
        {
            const double M=Measure(Legs[i],B,FootTarget(i).GetLocation()+Plan.Intent[i]*.05,Plan.MinBend,Plan.MaxBend).Margin;
            Cost+=.4*FMath::Max(0.,Reserve-M);
        }
        R.Nodes.Add(FNode{B,Best,Parent.Depth+1,0,Cost});
    }
    if (R.Path.IsEmpty()) return false;
    const FTransform Target=R.Path[R.Waypoint];
    const double Duration=FMath::Max(FVector::Dist(Current.GetLocation(),Target.GetLocation())/100.,
        Current.GetRotation().AngularDistance(Target.GetRotation())/FMath::DegreesToRadians(40.));
    FTransform Next;
    Next.Blend(Current,Target,FMath::Min(1.,Dt/FMath::Max(.00001,Duration)));
    if (!Safe(Current,Next) || !Goal(R.Path.Last()))
    {
        R.Path.Reset();
        R.Nodes.Reset();
        R.Waypoint=0;
        Plan.Reason=TEXT("route changed");
        return false;
    }
    Plan.Result=Next;
    Plan.Reason=FString::Printf(TEXT("L%d recovery %d/%d"),Id,R.Waypoint+1,R.Path.Num());
    if (Duration<=Dt && ++R.Waypoint==R.Path.Num())
    {
        Plan.Stalled[Id]=0;
        R=FRecovery();
    }
    return true;
}

void UQuadFootStepComponent::TracePose(float Dt)
{
    const bool Debug=PoseDebug.GetValueOnGameThread()!=0;
    const int Request=PoseDump.GetValueOnGameThread();
    if (Plan.History.Num()<360) Plan.History.AddDefaulted();
    FPoseFrame& F=Plan.History[Plan.Write];
    Plan.Write=(Plan.Write+1)%360;
    F.Time=Plan.Time;
    F.Body=Mesh->GetComponentTransform();
    F.Result=Plan.Result;
    F.Active[0]=ActiveLegID;
    F.Active[1]=OtherSwing.ActiveLegID;
    F.State[0]=uint8(Phase);
    F.State[1]=uint8(OtherSwing.Phase);
    F.Blocker=Plan.Block.GetActor() ? Plan.Block.GetActor()->GetFName() : NAME_None;
    F.BlockNormal=Plan.Block.Normal;
    F.Reason=Plan.Reason;
    bool Stuck=Plan.Recovery.Leg>=0 && Plan.Time-Plan.Recovery.Started>=.3;
    for (int i=0;i<4;++i)
    {
        F.Feet[i]=FootTarget(i).GetLocation();
        F.Contact[i]=Legs[i].Contact;
        F.Normals[i]=Legs[i].Normal;
        F.Grip[i]=Interaction ? uint8(Interaction->GetGripMode(i)) : 0;
        F.Intent[i]=Plan.Intent[i];
        F.Accepted[i]=(F.Feet[i]-Plan.Before[i])/Dt;
        Stuck |= Plan.Stalled[i]>=.3f;
        if (Debug)
        {
            const FReach M=Measure(Legs[i],F.Result,F.Feet[i],Plan.MinBend,Plan.MaxBend);
            const FColor Color=M.Margin<Reserve ? FColor::Red : FColor::Green;
            DrawDebugString(GetWorld(),F.Feet[i],FString::Printf(TEXT("L%d %.2f K%.0f Y%.0f P%.0f"),i,M.Margin,M.Knee,M.Yaw,M.Pitch),nullptr,Color,0.f);
            if (!F.Intent[i].IsNearlyZero())
                DrawDebugDirectionalArrow(GetWorld(),F.Feet[i],F.Feet[i]+F.Intent[i]*.25,5,Color);
        }
    }
    F.Ms=(FPlatformTime::Seconds()-Plan.Start)*1000.;
    if (Debug && GEngine) GEngine->AddOnScreenDebugMessage(73141,.1,FColor::Cyan,
        FString::Printf(TEXT("%.2f ms %s %s"),F.Ms,*F.Reason,*F.Blocker.ToString()));
    if (Request==Plan.DumpRequest && (!(Stuck || Plan.Recovery.Retry>Plan.Time) || Plan.Time<Plan.NextDump)) return;
    Plan.DumpRequest=Request;
    Plan.NextDump=Plan.Time+15;
    FString Log;
    for (int n=0;n<Plan.History.Num();++n)
    {
        const FPoseFrame& S=Plan.History[(Plan.Write+n)%Plan.History.Num()];
        if (S.Time<Plan.Time-3.) continue;
        Log+=FString::Printf(TEXT("%.3f %.3fms body=%s result=%s left=%d/%d right=%d/%d hit=%s normal=%s %s\n"),
            S.Time,S.Ms,*S.Body.ToString(),*S.Result.ToString(),S.Active[0],S.State[0],S.Active[1],S.State[1],
            *S.Blocker.ToString(),*S.BlockNormal.ToString(),*S.Reason);
        for (int i=0;i<4;++i)
        {
            const FReach M=Measure(Legs[i],S.Result,S.Feet[i],Plan.MinBend,Plan.MaxBend);
            Log+=FString::Printf(TEXT(" L%d foot=%s contact=%s normal=%s grip=%d input=%s actual=%s KYP=%.2f/%.2f/%.2f lengthGap=%.2f margin=%.4f\n"),
                i,*S.Feet[i].ToString(),*S.Contact[i].ToString(),*S.Normals[i].ToString(),S.Grip[i],
                *S.Intent[i].ToString(),*S.Accepted[i].ToString(),M.Knee,M.Yaw,M.Pitch,M.Gap[0],M.Margin);
        }
    }
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("QuadPose");
    const FString File=Dir/(FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S-%s"))+TEXT(".log"));
    Async(EAsyncExecution::ThreadPool,[Dir,File,Data=MoveTemp(Log)]()
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        FFileHelper::SaveStringToFile(Data,*File);
    });
}
