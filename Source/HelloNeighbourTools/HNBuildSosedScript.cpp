// /Game/sosed_controller: the game's unused test script for the Blueprint-scripted Neighbor (walk to a point, then the
// window cleaning animation), made to work on a Neighbor of its own (bOwnNeighbor) with a look-around in between. Place
// it in a level: the Neighbor appears where it stands once the path grid is built, and the game's Neighbor is not
// involved.

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HNGraphBuilder.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet/KismetMathLibrary.h"
#include "K2Node_SwitchInteger.h"
#include "Animation/AnimSequence.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNSosedScript, Log, All);

bool UHNImportCommandlet::BuildSosedScript()
{
	UBlueprint* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/sosed_controller.sosed_controller"));
	UClass* ControllerClass = FindObject<UClass>(nullptr, TEXT("/Script/HelloNeighbour.SosedController"));
	UAnimSequence* Cleaning = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/sosed/animations/neighbour_lowpoly_Anim_rig_Window_cleanin.neighbour_lowpoly_Anim_rig_Window_cleanin"));
	if (!BP || !ControllerClass || !Cleaning || BP->UbergraphPages.Num() == 0)
	{
		UE_LOG(LogHNSosedScript, Error, TEXT("sosed_controller, SosedController or the window cleaning animation is missing"));
		Errors++;
		return false;
	}

	UEdGraph* Graph = BP->UbergraphPages[0];
	TArray<UEdGraphNode*> Existing = Graph->Nodes;
	for (UEdGraphNode* N : Existing)
	{
		FBlueprintEditorUtils::RemoveNode(BP, N, true);
	}

	// OnActionFinish -> switch on state: 0 walk to the point at speed 600, 1 look around, 2 clean the window; state + 1
	FHNGraphBuilder G(BP, Graph, Errors);
	UK2Node_Event* Finished = G.OverrideEvent(ControllerClass, TEXT("OnActionFinish"), 0, 0);
	UK2Node_SwitchInteger* Switch = G.Add<UK2Node_SwitchInteger>(300, 0);
	for (int32 i = 0; i < 3; i++)
	{
		Switch->AddPinToSwitchNode();
	}
	UK2Node_VariableGet* State = G.Get(TEXT("state"), 100, 120);
	G.Link(G.Then(Finished), G.ExecIn(Switch));
	G.Link(G.Pin(State, TEXT("state")), Switch->GetSelectionPin());

	UK2Node_CallFunction* Speed = G.Call(ControllerClass, TEXT("PushSpeed"), 600, -200);
	UK2Node_CallFunction* Point = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 600, -60);
	UK2Node_CallFunction* Move = G.Call(ControllerClass, TEXT("MoveToLocation"), 900, -200);
	UK2Node_CallFunction* Look = G.Call(ControllerClass, TEXT("LookAround"), 900, 60);
	UK2Node_CallFunction* Clean = G.Call(ControllerClass, TEXT("PlayAnim"), 900, 220);
	UK2Node_VariableGet* StateNow = G.Get(TEXT("state"), 1200, 160);
	UK2Node_CallFunction* Plus = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1350, 160);
	UK2Node_VariableSet* Next = G.Set(TEXT("state"), 1600, 0);
	if (!Speed || !Point || !Move || !Look || !Clean || !Plus)
	{
		return false;
	}
	auto SetDefault = [&G](UEdGraphNode* Node, const TCHAR* PinName, const TCHAR* Value)
	{
		if (UEdGraphPin* P = G.Pin(Node, PinName))
		{
			P->DefaultValue = Value;
		}
	};
	SetDefault(Speed, TEXT("speed"), TEXT("600.0"));
	SetDefault(Point, TEXT("X"), TEXT("300.0"));
	SetDefault(Point, TEXT("Y"), TEXT("4000.0"));
	SetDefault(Point, TEXT("Z"), TEXT("100.0"));
	SetDefault(Look, TEXT("duration"), TEXT("5.0"));
	SetDefault(Clean, TEXT("autoDefault"), TEXT("false"));
	SetDefault(Plus, TEXT("B"), TEXT("1"));
	if (UEdGraphPin* P = G.Pin(Clean, TEXT("animation")))
	{
		P->DefaultObject = Cleaning;
	}

	G.Link(G.Pin(Switch, TEXT("0")), G.ExecIn(Speed));
	G.Link(G.Then(Speed), G.ExecIn(Move));
	G.Link(FHNGraphBuilder::Result(Point), G.Pin(Move, TEXT("location")));
	G.Link(G.Then(Move), G.ExecIn(Next));
	G.Link(G.Pin(Switch, TEXT("1")), G.ExecIn(Look));
	G.Link(G.Then(Look), G.ExecIn(Next));
	G.Link(G.Pin(Switch, TEXT("2")), G.ExecIn(Clean));
	G.Link(G.Then(Clean), G.ExecIn(Next));
	G.Link(G.Pin(StateNow, TEXT("state")), G.Pin(Plus, TEXT("A")));
	G.Link(FHNGraphBuilder::Result(Plus), G.Pin(Next, TEXT("state")));

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	if (!CompileBlueprintChecked(BP))
	{
		return false;
	}

	// its own Neighbor, not the game's
	UObject* CDO = BP->GeneratedClass->GetDefaultObject();
	UBoolProperty* OwnNeighbor = FindField<UBoolProperty>(BP->GeneratedClass, TEXT("bOwnNeighbor"));
	if (!OwnNeighbor)
	{
		UE_LOG(LogHNSosedScript, Error, TEXT("SosedController has no bOwnNeighbor"));
		Errors++;
		return false;
	}
	OwnNeighbor->SetPropertyValue_InContainer(CDO, true);
	CDO->MarkPackageDirty();

	UE_LOG(LogHNSosedScript, Display, TEXT("sosed_controller: walk to (300, 4000, 100), look around 5 s, window cleaning; own Neighbor"));
	return SaveAsset(BP);
}
