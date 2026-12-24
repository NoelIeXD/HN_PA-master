// Sound cues and anim Blueprints of the game, rebuilt from the cooked data (HNX) with editor graphs.

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HnxFile.h"
#include "HNGraphBuilder.h"
#include "AssetRegistryModule.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNode.h"
#include "SoundCueGraph/SoundCueGraph.h"
#include "SoundCueGraph/SoundCueGraphNode.h"
#include "SoundCueGraph/SoundCueGraphNode_Root.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimInstance.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet/KismetMathLibrary.h"
#include "AnimationGraph.h"
#include "AnimationStateMachineGraph.h"
#include "AnimationStateGraph.h"
#include "AnimationTransitionGraph.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_StateMachine.h"
#include "AnimGraphNode_StateResult.h"
#include "AnimGraphNode_TransitionResult.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_LookAt.h"
#include "AnimGraphNode_LocalToComponentSpace.h"
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimStateNode.h"
#include "AnimStateEntryNode.h"
#include "AnimStateTransitionNode.h"
#include "K2Node_TransitionRuleGetter.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNBuild, Log, All);

// Classes of the game module (looked up by name: the module does not export them)
static UClass* GameClass(const TCHAR* Name)
{
	UClass* Class = FindObject<UClass>(nullptr, *(FString(TEXT("/Script/HelloNeighbour.")) + Name));
	checkf(Class, TEXT("Game class %s not found"), Name);
	return Class;
}

// ------------------------------------------------------------------------------------------------- packages

UPackage* UHNImportCommandlet::NewAssetPackage(const FString& PackageName, const FString& AssetName)
{
	// Built from scratch every time: the package is created empty (an existing file is replaced when saving).
	// Anything already loaded under that name (a re-run in the same process) is moved out of the way first.
	UPackage* Package = CreatePackage(nullptr, *PackageName);
	TArray<UObject*> Existing;
	GetObjectsWithOuter(Package, Existing, false);
	for (UObject* Old : Existing)
	{
		Old->ClearFlags(RF_Standalone | RF_Public);
		Old->Rename(*MakeUniqueObjectName(GetTransientPackage(), Old->GetClass()).ToString(), GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders | REN_NonTransactional);
	}
	return Package;
}

// ------------------------------------------------------------------------------------------------- sound cues

int32 UHNImportCommandlet::BuildSoundCues(FHnxFile& Hnx)
{
	int32 Built = 0;
	for (int32 i = 1; i <= Hnx.Objects.Num(); i++)
	{
		FHnxObject& CueObj = *Hnx.Get(i);
		if (CueObj.Kind != 1 || CueObj.Outer != 0 || CueObj.ClassPath != TEXT("/Script/Engine.SoundCue"))
		{
			continue;
		}
		FString PackageName, Dummy;
		CueObj.Path.Split(TEXT("."), &PackageName, &Dummy);
		UPackage* Package = NewAssetPackage(PackageName, CueObj.Name);
		USoundCue* Cue = NewObject<USoundCue>(Package, *CueObj.Name, RF_Public | RF_Standalone | RF_Transactional);
		Hnx.SetResolved(i, Cue);

		// nodes first (their child links point at each other), then their properties, then the graph nodes
		TArray<int32> NodeIdx = Hnx.Children(i);
		TArray<USoundNode*> Nodes;
		for (int32 n : NodeIdx)
		{
			FHnxObject& NodeObj = *Hnx.Get(n);
			UClass* NodeClass = FindObject<UClass>(nullptr, *NodeObj.ClassPath);
			if (!NodeClass || !NodeClass->IsChildOf(USoundNode::StaticClass()))
			{
				UE_LOG(LogHNBuild, Error, TEXT("%s: unknown sound node class %s"), *NodeObj.Path, *NodeObj.ClassPath);
				Errors++;
				continue;
			}
			USoundNode* Node = NewObject<USoundNode>(Cue, NodeClass, *NodeObj.Name, RF_Transactional);
			Hnx.SetResolved(n, Node);
			Nodes.Add(Node);
		}
		for (int32 k = 0; k < NodeIdx.Num(); k++)
		{
			if (USoundNode* Node = Cast<USoundNode>(Hnx.Get(NodeIdx[k])->Resolved))
			{
				Hnx.ApplyTags(NodeIdx[k], Node);
			}
		}
		Hnx.ApplyTags(i, Cue);
		for (USoundNode* Node : Nodes)
		{
			Cue->AllNodes.Add(Node);
			Cue->SetupSoundNode(Node, false);
		}
		Cue->LinkGraphNodesFromSoundNodes();

		// layout: the output on the right, each level of inputs 280 units further left
		TFunction<void(USoundNode*, int32, int32&)> Place = [&](USoundNode* Node, int32 Depth, int32& Row)
		{
			if (!Node || !Node->GraphNode)
			{
				return;
			}
			Node->GraphNode->NodePosX = -280 * Depth;
			Node->GraphNode->NodePosY = 120 * Row;
			bool bFirst = true;
			for (USoundNode* Child : Node->ChildNodes)
			{
				if (!bFirst)
				{
					Row++;
				}
				bFirst = false;
				Place(Child, Depth + 1, Row);
			}
		};
		int32 Row = 0;
		Place(Cue->FirstNode, 1, Row);

		Cue->PostEditChange();
		FAssetRegistryModule::AssetCreated(Cue);
		if (SaveAsset(Cue))
		{
			Built++;
			UE_LOG(LogHNBuild, Display, TEXT("Sound cue %s: %d nodes, duration %.3f"), *Cue->GetPathName(), Nodes.Num(), Cue->GetDuration());
		}
	}
	return Built;
}

// ------------------------------------------------------------------------------------------------- anim Blueprints

namespace
{
	FGuid GuidOfProperty(const FString& PropertyName)
	{
		FString Hex = PropertyName.Right(32);
		FGuid Guid;
		FGuid::Parse(Hex, Guid);
		return Guid;
	}

	// Pose links and exposed-input handlers of an anim node are compiler output: keep them at their defaults on the
	// graph node (the compiler fills them on the generated class)
	void ResetCompilerFields(UScriptStruct* Struct, void* Data)
	{
		for (TFieldIterator<UStructProperty> It(Struct); It; ++It)
		{
			UStructProperty* Prop = *It;
			const FString Name = Prop->Struct->GetName();
			void* Value = Prop->ContainerPtrToValuePtr<void>(Data);
			if (Name == TEXT("PoseLink") || Name == TEXT("ComponentSpacePoseLink") || Name == TEXT("PoseLinkBase"))
			{
				((FPoseLinkBase*)Value)->LinkID = INDEX_NONE;
			}
			else if (Name == TEXT("ExposedValueHandler"))
			{
				Prop->DestroyValue(Value);
				Prop->InitializeValue(Value);
			}
		}
	}
}

// Applies the cooked values of an anim node (stored on the generated class's defaults as AnimGraphNode_<Type>_<Guid>)
// to a graph node, and gives the graph node the original GUID so the compiled property has the same name.
bool UHNImportCommandlet::SetupAnimNode(FHnxFile& Hnx, const FHnxObject& CDO, UAnimGraphNode_Base* Node, const FString& PropertyName, const TCHAR* ObjectName)
{
	Node->NodeGuid = GuidOfProperty(PropertyName);
	if (ObjectName)
	{
		Node->Rename(ObjectName, nullptr, REN_DontCreateRedirectors | REN_ForceNoResetLoaders | REN_NonTransactional);
	}
	const FHnxStruct* S = CDO.FindStruct(PropertyName);
	UStructProperty* NodeProp = FindField<UStructProperty>(Node->GetClass(), TEXT("Node"));
	if (!S || !NodeProp)
	{
		UE_LOG(LogHNBuild, Error, TEXT("No cooked values for %s"), *PropertyName);
		Errors++;
		return false;
	}
	void* NodeData = NodeProp->ContainerPtrToValuePtr<void>(Node);
	if (!Hnx.ApplyStruct(S->Tags, NodeProp->Struct, NodeData))
	{
		Errors++;
		return false;
	}
	ResetCompilerFields(NodeProp->Struct, NodeData);
	return true;
}

static void ShowPin(UAnimGraphNode_Base* Node, FName Property)
{
	for (FOptionalPinFromProperty& Opt : Node->ShowPinForProperties)
	{
		if (Opt.PropertyName == Property)
		{
			Opt.bShowPin = true;
		}
	}
	Node->ReconstructNode();
}

UAnimBlueprint* UHNImportCommandlet::NewAnimBlueprint(const FString& PackageName, const FString& Name, USkeleton* Skeleton)
{
	UPackage* Package = NewAssetPackage(PackageName, Name);
	UAnimBlueprint* BP = CastChecked<UAnimBlueprint>(FKismetEditorUtilities::CreateBlueprint(UAnimInstance::StaticClass(), Package, *Name,
		BPTYPE_Normal, UAnimBlueprint::StaticClass(), UAnimBlueprintGeneratedClass::StaticClass(), FName(TEXT("HNImport"))));
	BP->TargetSkeleton = Skeleton;
	// start from empty event graphs (no placeholder nodes)
	for (UEdGraph* Graph : BP->UbergraphPages)
	{
		TArray<UEdGraphNode*> Existing = Graph->Nodes;
		for (UEdGraphNode* N : Existing)
		{
			FBlueprintEditorUtils::RemoveNode(BP, N, true);
		}
	}
	return BP;
}

static UEdGraph* FindAnimGraph(UBlueprint* BP)
{
	for (UEdGraph* Graph : BP->FunctionGraphs)
	{
		if (Graph->GetFName() == UEdGraphSchema_K2::GN_AnimGraph)
		{
			return Graph;
		}
	}
	return nullptr;
}

static UAnimStateNode* AddState(UEdGraph* MachineGraph, const TCHAR* Name, int32 X, int32 Y)
{
	FGraphNodeCreator<UAnimStateNode> Creator(*MachineGraph);
	UAnimStateNode* State = Creator.CreateNode(false);
	State->NodePosX = X;
	State->NodePosY = Y;
	Creator.Finalize();
	FBlueprintEditorUtils::RenameGraph(State->BoundGraph, Name);
	return State;
}

static UAnimStateTransitionNode* AddTransition(UEdGraph* MachineGraph, UAnimStateNode* From, UAnimStateNode* To, float Crossfade)
{
	FGraphNodeCreator<UAnimStateTransitionNode> Creator(*MachineGraph);
	UAnimStateTransitionNode* T = Creator.CreateNode(false);
	T->NodePosX = (From->NodePosX + To->NodePosX) / 2;
	T->NodePosY = (From->NodePosY + To->NodePosY) / 2;
	Creator.Finalize();
	T->CreateConnections(From, To);
	T->CrossfadeDuration = Crossfade;
	T->CrossfadeMode = ETransitionBlendMode::TBM_Cubic;
	T->LogicType = ETransitionLogicType::TLT_StandardBlend;
	return T;
}

static UK2Node_TransitionRuleGetter* AddTimeFractionGetter(UEdGraph* Graph, UAnimStateNode* State, UAnimGraphNode_Base* Player, int32 X, int32 Y)
{
	FGraphNodeCreator<UK2Node_TransitionRuleGetter> Creator(*Graph);
	UK2Node_TransitionRuleGetter* Getter = Creator.CreateNode(false);
	Getter->GetterType = ETransitionGetter::AnimationAsset_GetCurrentTimeFraction;
	Getter->AssociatedAnimAssetPlayerNode = Player;
	Getter->AssociatedStateNode = State;
	Getter->NodePosX = X;
	Getter->NodePosY = Y;
	Creator.Finalize();
	return Getter;
}

static UEdGraphPin* OutputPinOf(UEdGraphNode* Node)
{
	for (UEdGraphPin* P : Node->Pins)
	{
		if (P->Direction == EGPD_Output)
		{
			return P;
		}
	}
	return nullptr;
}

bool UHNImportCommandlet::FinishBlueprint(UBlueprint* BP)
{
	FCompilerResultsLog Results;
	FKismetEditorUtilities::CompileBlueprint(BP, false, false, false, &Results);
	for (const TSharedRef<FTokenizedMessage>& Msg : Results.Messages)
	{
		if (Msg->GetSeverity() == EMessageSeverity::Error || Msg->GetSeverity() == EMessageSeverity::CriticalError)
		{
			UE_LOG(LogHNBuild, Error, TEXT("%s: %s"), *BP->GetName(), *Msg->ToText().ToString());
		}
		else if (Msg->GetSeverity() == EMessageSeverity::Warning || Msg->GetSeverity() == EMessageSeverity::PerformanceWarning)
		{
			UE_LOG(LogHNBuild, Warning, TEXT("%s: %s"), *BP->GetName(), *Msg->ToText().ToString());
		}
	}
	if (BP->Status != BS_UpToDate && BP->Status != BS_UpToDateWithWarnings)
	{
		UE_LOG(LogHNBuild, Error, TEXT("%s did not compile (status %d)"), *BP->GetPathName(), (int32)BP->Status);
		Errors++;
		return false;
	}
	FAssetRegistryModule::AssetCreated(BP);
	return SaveAsset(BP);
}

// /Game/sosed/NewAnimBlueprint: the Neighbor. One state ("Idle/Run2"): blend space by |speed|, head looking at the
// target the AI sets.
bool UHNImportCommandlet::BuildNeighborAnimBP(FHnxFile& Hnx)
{
	const FHnxObject* CDO = Hnx.Find(TEXT("/Game/sosed/NewAnimBlueprint.Default__NewAnimBlueprint_C"));
	USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, TEXT("/Game/sosed/animations/neighbour_lowpoly_Skeleton.neighbour_lowpoly_Skeleton"));
	if (!CDO || !Skeleton)
	{
		UE_LOG(LogHNBuild, Error, TEXT("NewAnimBlueprint: cooked data or skeleton missing"));
		Errors++;
		return false;
	}
	UAnimBlueprint* BP = NewAnimBlueprint(TEXT("/Game/sosed/NewAnimBlueprint"), TEXT("NewAnimBlueprint"), Skeleton);
	const UEdGraphSchema_K2* K2 = GetDefault<UEdGraphSchema_K2>();
	// (the compiled class lists variables in reverse order of creation; this reproduces the original class)
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("Speed"), FEdGraphPinType(K2->PC_Float, TEXT(""), nullptr, false, false));
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("IsLookaround"), FEdGraphPinType(K2->PC_Boolean, TEXT(""), nullptr, false, false));
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("HeadTarget"), FEdGraphPinType(K2->PC_Struct, TEXT(""), FindObjectChecked<UScriptStruct>(UObject::StaticClass(), TEXT("Vector")), false, false));
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("IsJump"), FEdGraphPinType(K2->PC_Boolean, TEXT(""), nullptr, false, false));

	// ---- event graph
	{
		FHNGraphBuilder G(BP, BP->UbergraphPages[0], Errors);
		UK2Node_Event* Update = G.OverrideEvent(UAnimInstance::StaticClass(), TEXT("BlueprintUpdateAnimation"), 0, 0);
		UK2Node_CallFunction* Owner1 = G.Call(UAnimInstance::StaticClass(), TEXT("TryGetPawnOwner"), 0, 160);
		UK2Node_DynamicCast* AsChar = G.CastTo(GameClass(TEXT("CharacterEx")), 300, 0);
		UK2Node_CallFunction* GetSpeed = G.Call(GameClass(TEXT("CharacterEx")), TEXT("GetSpeed"), 600, 0);
		UK2Node_VariableSet* SetSpeed = G.Set(TEXT("Speed"), 900, 0);
		UK2Node_DynamicCast* AsHuman = G.CastTo(GameClass(TEXT("Human")), 1150, 0);
		UK2Node_CallFunction* IsJumped = G.Call(GameClass(TEXT("CharacterEx")), TEXT("IsJumped"), 1450, 0);
		UK2Node_CallFunction* Or = G.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1700, 160);
		UK2Node_VariableSet* SetJump = G.Set(TEXT("IsJump"), 1950, 0);
		UK2Node_CallFunction* Owner2 = G.Call(UAnimInstance::StaticClass(), TEXT("TryGetPawnOwner"), 1950, 360);
		UK2Node_DynamicCast* AsSosed = G.CastTo(GameClass(TEXT("Sosed")), 2200, 0);
		UK2Node_CallFunction* Head = G.Call(GameClass(TEXT("Sosed")), TEXT("HeadGetTarget"), 2500, 0);
		UK2Node_VariableSet* SetHead = G.Set(TEXT("HeadTarget"), 2800, 0);
		UK2Node_CallFunction* Look = G.Call(GameClass(TEXT("Sosed")), TEXT("IsLookaround"), 3050, 0);
		UK2Node_VariableSet* SetLook = G.Set(TEXT("IsLookaround"), 3300, 0);

		G.Link(G.Then(Update), G.ExecIn(AsChar));
		G.Link(G.Result(Owner1), AsChar->GetCastSourcePin());
		G.Link(AsChar->GetValidCastPin(), G.ExecIn(GetSpeed));
		G.Link(AsChar->GetCastResultPin(), G.Self(GetSpeed));
		G.Link(G.Then(GetSpeed), G.ExecIn(SetSpeed));
		G.Link(G.Result(GetSpeed), G.Pin(SetSpeed, TEXT("Speed")));
		G.Link(G.Then(SetSpeed), G.ExecIn(AsHuman));
		G.Link(AsChar->GetCastResultPin(), AsHuman->GetCastSourcePin());
		G.Link(AsHuman->GetValidCastPin(), G.ExecIn(IsJumped));
		G.Link(AsHuman->GetCastResultPin(), G.Self(IsJumped));
		G.Link(G.Result(IsJumped), G.Pin(Or, TEXT("A")));
		G.Link(G.Then(IsJumped), G.ExecIn(SetJump));
		G.Link(AsHuman->GetInvalidCastPin(), G.ExecIn(SetJump));
		G.Link(G.Result(Or), G.Pin(SetJump, TEXT("IsJump")));
		G.Link(G.Then(SetJump), G.ExecIn(AsSosed));
		G.Link(G.Result(Owner2), AsSosed->GetCastSourcePin());
		G.Link(AsSosed->GetValidCastPin(), G.ExecIn(Head));
		G.Link(AsSosed->GetCastResultPin(), G.Self(Head));
		G.Link(G.Then(Head), G.ExecIn(SetHead));
		G.Link(G.Result(Head), G.Pin(SetHead, TEXT("HeadTarget")));
		G.Link(G.Then(SetHead), G.ExecIn(Look));
		G.Link(AsSosed->GetCastResultPin(), G.Self(Look));
		G.Link(G.Then(Look), G.ExecIn(SetLook));
		G.Link(G.Result(Look), G.Pin(SetLook, TEXT("IsLookaround")));
	}

	// ---- anim graph
	UEdGraph* AnimGraph = FindAnimGraph(BP);
	TArray<UAnimGraphNode_Root*> Roots;
	AnimGraph->GetNodesOfClass(Roots);
	if (Roots.Num() != 1)
	{
		UE_LOG(LogHNBuild, Error, TEXT("NewAnimBlueprint: no result node in the anim graph"));
		Errors++;
		return false;
	}
	FHNGraphBuilder A(BP, AnimGraph, Errors);
	SetupAnimNode(Hnx, *CDO, Roots[0], TEXT("AnimGraphNode_Root_005F6BD947A0D2ABB277F48FC3418642"), nullptr);
	UAnimGraphNode_StateMachine* Machine = A.Add<UAnimGraphNode_StateMachine>(-300, 0);
	SetupAnimNode(Hnx, *CDO, Machine, TEXT("AnimGraphNode_StateMachine_AD3AE27345C01FE660B3748B4618E114"), nullptr);
	FBlueprintEditorUtils::RenameGraph(Machine->EditorStateMachineGraph, TEXT("State Machine"));
	A.Link(FHNGraphBuilder::PosePin(Machine, EGPD_Output), FHNGraphBuilder::PosePin(Roots[0], EGPD_Input));

	UEdGraph* MachineGraph = Machine->EditorStateMachineGraph;
	UAnimStateNode* State = AddState(MachineGraph, TEXT("Idle/Run2"), 200, 0);
	{
		FHNGraphBuilder E(BP, MachineGraph, Errors);
		E.Link(OutputPinOf(CastChecked<UAnimationStateMachineGraph>(MachineGraph)->EntryNode), State->GetInputPin());
	}

	UAnimationStateGraph* StateGraph = CastChecked<UAnimationStateGraph>(State->BoundGraph);
	FHNGraphBuilder S(BP, StateGraph, Errors);
	UAnimGraphNode_StateResult* StateResult = StateGraph->GetResultNode();
	SetupAnimNode(Hnx, *CDO, StateResult, TEXT("AnimGraphNode_StateResult_C072F351458671E30FD66E8628122294"), nullptr);
	UAnimGraphNode_ComponentToLocalSpace* ToLocal = S.Add<UAnimGraphNode_ComponentToLocalSpace>(-250, 0);
	SetupAnimNode(Hnx, *CDO, ToLocal, TEXT("AnimGraphNode_ComponentToLocalSpace_9C6DB5B44C6EB57742FBBC90191A01ED"), nullptr);
	UAnimGraphNode_LookAt* LookAt = S.Add<UAnimGraphNode_LookAt>(-550, 0);
	SetupAnimNode(Hnx, *CDO, LookAt, TEXT("AnimGraphNode_LookAt_FCC3C08E43B8EE9DEFE77788920620B6"), TEXT("AnimGraphNode_LookAt_5"));
	ShowPin(LookAt, TEXT("LookAtLocation"));
	UAnimGraphNode_LocalToComponentSpace* ToComponent = S.Add<UAnimGraphNode_LocalToComponentSpace>(-850, 0);
	SetupAnimNode(Hnx, *CDO, ToComponent, TEXT("AnimGraphNode_LocalToComponentSpace_7CFB2E74499953E4699C39B2BF572373"), nullptr);
	UAnimGraphNode_BlendSpacePlayer* Blend = S.Add<UAnimGraphNode_BlendSpacePlayer>(-1150, 0);
	SetupAnimNode(Hnx, *CDO, Blend, TEXT("AnimGraphNode_BlendSpacePlayer_1BAC806C493E3EB60F8175A3CF01D6B6"), TEXT("AnimGraphNode_BlendSpacePlayer_5"));
	Blend->ReconstructNode();
	UK2Node_VariableGet* GetSpeed = S.Get(TEXT("Speed"), -1600, 60);
	UK2Node_CallFunction* Abs = S.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), -1400, 60);
	UK2Node_VariableGet* GetHead = S.Get(TEXT("HeadTarget"), -800, 160);

	S.Link(FHNGraphBuilder::PosePin(Blend, EGPD_Output), FHNGraphBuilder::PosePin(ToComponent, EGPD_Input));
	S.Link(FHNGraphBuilder::PosePin(ToComponent, EGPD_Output), FHNGraphBuilder::PosePin(LookAt, EGPD_Input));
	S.Link(FHNGraphBuilder::PosePin(LookAt, EGPD_Output), FHNGraphBuilder::PosePin(ToLocal, EGPD_Input));
	S.Link(FHNGraphBuilder::PosePin(ToLocal, EGPD_Output), FHNGraphBuilder::PosePin(StateResult, EGPD_Input));
	S.Link(S.Pin(GetSpeed, TEXT("Speed")), S.Pin(Abs, TEXT("A")));
	S.Link(FHNGraphBuilder::Result(Abs), S.Pin(Blend, TEXT("X")));
	S.Link(S.Pin(GetHead, TEXT("HeadTarget")), S.Pin(LookAt, TEXT("LookAtLocation")));

	return FinishBlueprint(BP);
}

// /Game/player/player_blueprint: the player's shadow body. Idle/Move/Walk blend space and a three-part jump.
bool UHNImportCommandlet::BuildPlayerAnimBP(FHnxFile& Hnx)
{
	const FHnxObject* CDO = Hnx.Find(TEXT("/Game/player/player_blueprint.Default__player_blueprint_C"));
	USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, TEXT("/Game/sosed/animations/neighbour_lowpoly_Skeleton.neighbour_lowpoly_Skeleton"));
	if (!CDO || !Skeleton)
	{
		UE_LOG(LogHNBuild, Error, TEXT("player_blueprint: cooked data or skeleton missing"));
		Errors++;
		return false;
	}
	UAnimBlueprint* BP = NewAnimBlueprint(TEXT("/Game/player/player_blueprint"), TEXT("player_blueprint"), Skeleton);
	const UEdGraphSchema_K2* K2 = GetDefault<UEdGraphSchema_K2>();
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("IsMove"), FEdGraphPinType(K2->PC_Boolean, TEXT(""), nullptr, false, false));
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("IsJump"), FEdGraphPinType(K2->PC_Boolean, TEXT(""), nullptr, false, false));
	FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("Speed"), FEdGraphPinType(K2->PC_Float, TEXT(""), nullptr, false, false));

	// ---- event graph
	{
		FHNGraphBuilder G(BP, BP->UbergraphPages[0], Errors);
		UK2Node_Event* Update = G.OverrideEvent(UAnimInstance::StaticClass(), TEXT("BlueprintUpdateAnimation"), 0, 0);
		UK2Node_CallFunction* Owner = G.Call(UAnimInstance::StaticClass(), TEXT("TryGetPawnOwner"), 0, 160);
		UK2Node_DynamicCast* AsChar = G.CastTo(GameClass(TEXT("CharacterEx")), 300, 0);
		UK2Node_CallFunction* IsMoving = G.Call(GameClass(TEXT("CharacterEx")), TEXT("IsMoving"), 600, 0);
		UK2Node_VariableSet* SetMove = G.Set(TEXT("IsMove"), 850, 0);
		UK2Node_CallFunction* IsJumped = G.Call(GameClass(TEXT("CharacterEx")), TEXT("IsJumped"), 1100, 0);
		UK2Node_VariableSet* SetJump = G.Set(TEXT("IsJump"), 1350, 0);
		UK2Node_CallFunction* GetSpeed = G.Call(GameClass(TEXT("CharacterEx")), TEXT("GetSpeed"), 1600, 0);
		UK2Node_VariableSet* SetSpeed = G.Set(TEXT("Speed"), 1850, 0);

		G.Link(G.Then(Update), G.ExecIn(AsChar));
		G.Link(G.Result(Owner), AsChar->GetCastSourcePin());
		G.Link(AsChar->GetValidCastPin(), G.ExecIn(IsMoving));
		G.Link(AsChar->GetCastResultPin(), G.Self(IsMoving));
		G.Link(G.Then(IsMoving), G.ExecIn(SetMove));
		G.Link(G.Result(IsMoving), G.Pin(SetMove, TEXT("IsMove")));
		G.Link(G.Then(SetMove), G.ExecIn(IsJumped));
		G.Link(AsChar->GetCastResultPin(), G.Self(IsJumped));
		G.Link(G.Then(IsJumped), G.ExecIn(SetJump));
		G.Link(G.Result(IsJumped), G.Pin(SetJump, TEXT("IsJump")));
		G.Link(G.Then(SetJump), G.ExecIn(GetSpeed));
		G.Link(AsChar->GetCastResultPin(), G.Self(GetSpeed));
		G.Link(G.Then(GetSpeed), G.ExecIn(SetSpeed));
		G.Link(G.Result(GetSpeed), G.Pin(SetSpeed, TEXT("Speed")));
	}

	// ---- anim graph
	UEdGraph* AnimGraph = FindAnimGraph(BP);
	TArray<UAnimGraphNode_Root*> Roots;
	AnimGraph->GetNodesOfClass(Roots);
	if (Roots.Num() != 1)
	{
		UE_LOG(LogHNBuild, Error, TEXT("player_blueprint: no result node in the anim graph"));
		Errors++;
		return false;
	}
	FHNGraphBuilder A(BP, AnimGraph, Errors);
	SetupAnimNode(Hnx, *CDO, Roots[0], TEXT("AnimGraphNode_Root_006DF04041BCD002A6D7BBB657320084"), nullptr);
	UAnimGraphNode_StateMachine* Machine = A.Add<UAnimGraphNode_StateMachine>(-300, 0);
	SetupAnimNode(Hnx, *CDO, Machine, TEXT("AnimGraphNode_StateMachine_58332BDE43705724D1F64AB4D39FB68C"), nullptr);
	FBlueprintEditorUtils::RenameGraph(Machine->EditorStateMachineGraph, TEXT("StateMachine"));
	A.Link(FHNGraphBuilder::PosePin(Machine, EGPD_Output), FHNGraphBuilder::PosePin(Roots[0], EGPD_Input));

	UEdGraph* MachineGraph = Machine->EditorStateMachineGraph;
	UAnimStateNode* Idle = AddState(MachineGraph, TEXT("Idle/Move/Walk"), 200, 0);
	UAnimStateNode* JumpStart = AddState(MachineGraph, TEXT("JumpStart"), 500, -200);
	UAnimStateNode* JumpLoop = AddState(MachineGraph, TEXT("JumpLoop"), 800, 0);
	UAnimStateNode* JumpEnd = AddState(MachineGraph, TEXT("JumpEnd"), 500, 200);
	{
		FHNGraphBuilder E(BP, MachineGraph, Errors);
		E.Link(OutputPinOf(CastChecked<UAnimationStateMachineGraph>(MachineGraph)->EntryNode), Idle->GetInputPin());
	}

	// state graphs
	UAnimGraphNode_SequencePlayer* Players[3] = { nullptr, nullptr, nullptr };
	{
		UAnimationStateGraph* G = CastChecked<UAnimationStateGraph>(Idle->BoundGraph);
		FHNGraphBuilder S(BP, G, Errors);
		SetupAnimNode(Hnx, *CDO, G->GetResultNode(), TEXT("AnimGraphNode_StateResult_AA50E2364EB4EDFA9A8D15B505AA4082"), nullptr);
		UAnimGraphNode_BlendSpacePlayer* Blend = S.Add<UAnimGraphNode_BlendSpacePlayer>(-350, 0);
		SetupAnimNode(Hnx, *CDO, Blend, TEXT("AnimGraphNode_BlendSpacePlayer_8A0FEA874762631B6745B1BC0D903251"), TEXT("AnimGraphNode_BlendSpacePlayer_17"));
		ShowPin(Blend, TEXT("PlayRate"));
		UK2Node_VariableGet* GetSpeed = S.Get(TEXT("Speed"), -900, 40);
		UK2Node_CallFunction* Abs = S.Call(UKismetMathLibrary::StaticClass(), TEXT("Abs"), -700, 0);
		UK2Node_CallFunction* Div = S.Call(UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), -560, 120);
		S.Link(FHNGraphBuilder::PosePin(Blend, EGPD_Output), FHNGraphBuilder::PosePin(G->GetResultNode(), EGPD_Input));
		S.Link(S.Pin(GetSpeed, TEXT("Speed")), S.Pin(Abs, TEXT("A")));
		S.Link(S.Pin(GetSpeed, TEXT("Speed")), S.Pin(Div, TEXT("A")));
		S.Link(FHNGraphBuilder::Result(Abs), S.Pin(Div, TEXT("B")));
		S.Link(FHNGraphBuilder::Result(Abs), S.Pin(Blend, TEXT("X")));
		S.Link(FHNGraphBuilder::Result(Div), S.Pin(Blend, TEXT("PlayRate")));
	}
	const TCHAR* ResultProps[3] = { TEXT("AnimGraphNode_StateResult_907FDC3F494B0C8F9A73B79C53D63FD4"), TEXT("AnimGraphNode_StateResult_189328F04D576E909C14E98C6D80CB17"), TEXT("AnimGraphNode_StateResult_80A2469A42BC89E461116A9D6BF63E79") };
	const TCHAR* PlayerProps[3] = { TEXT("AnimGraphNode_SequencePlayer_61D1B30B4FA78B2964F3EEB06375CC97"), TEXT("AnimGraphNode_SequencePlayer_415D36EC4AFA3D4016D6F784E1EA6E4B"), TEXT("AnimGraphNode_SequencePlayer_DCB531AA45C7A693989C19B7D2EAA508") };
	UAnimStateNode* JumpStates[3] = { JumpStart, JumpLoop, JumpEnd };
	for (int32 k = 0; k < 3; k++)
	{
		UAnimationStateGraph* G = CastChecked<UAnimationStateGraph>(JumpStates[k]->BoundGraph);
		FHNGraphBuilder S(BP, G, Errors);
		SetupAnimNode(Hnx, *CDO, G->GetResultNode(), ResultProps[k], nullptr);
		Players[k] = S.Add<UAnimGraphNode_SequencePlayer>(-350, 0);
		SetupAnimNode(Hnx, *CDO, Players[k], PlayerProps[k], nullptr);
		Players[k]->ReconstructNode();
		S.Link(FHNGraphBuilder::PosePin(Players[k], EGPD_Output), FHNGraphBuilder::PosePin(G->GetResultNode(), EGPD_Input));
	}

	// transitions, in the original order (their index in the compiled state machine)
	struct FRule { UAnimStateNode* From; UAnimStateNode* To; const TCHAR* Prop; const TCHAR* Name; };
	const FRule Rules[4] = {
		{ JumpStart, JumpLoop, TEXT("AnimGraphNode_TransitionResult_FF0D33EE4B5428F70AFCFB87682F6B5F"), TEXT("AnimGraphNode_TransitionResult_45") },
		{ JumpLoop, JumpEnd, TEXT("AnimGraphNode_TransitionResult_7AB1E92F4A803547A93C5FB4A1F4F571"), TEXT("AnimGraphNode_TransitionResult_46") },
		{ JumpEnd, Idle, TEXT("AnimGraphNode_TransitionResult_AA6EB41342FB927F4E77099F41E98449"), TEXT("AnimGraphNode_TransitionResult_47") },
		{ Idle, JumpStart, TEXT("AnimGraphNode_TransitionResult_CC91F2E74A1381596AB3F7ADFC7094D1"), TEXT("AnimGraphNode_TransitionResult_44") },
	};
	for (int32 k = 0; k < 4; k++)
	{
		UAnimStateTransitionNode* T = AddTransition(MachineGraph, Rules[k].From, Rules[k].To, 0.2f);
		UAnimationTransitionGraph* G = CastChecked<UAnimationTransitionGraph>(T->BoundGraph);
		UAnimGraphNode_TransitionResult* R = G->GetResultNode();
		SetupAnimNode(Hnx, *CDO, R, Rules[k].Prop, Rules[k].Name);
		FHNGraphBuilder S(BP, G, Errors);
		UEdGraphPin* Can = S.Pin(R, TEXT("bCanEnterTransition"));
		if (k == 0 || k == 2)
		{
			// current time (ratio) of the jump start / jump end sequence >= 0.98
			UAnimStateNode* State = k == 0 ? JumpStart : JumpEnd;
			UAnimGraphNode_SequencePlayer* Player = k == 0 ? Players[0] : Players[2];
			UK2Node_TransitionRuleGetter* Getter = AddTimeFractionGetter(G, State, Player, -500, 0);
			UK2Node_CallFunction* Ge = S.Call(UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), -250, 0);
			S.Link(OutputPinOf(Getter), S.Pin(Ge, TEXT("A")));
			if (UEdGraphPin* B = S.Pin(Ge, TEXT("B")))
			{
				B->DefaultValue = TEXT("0.98");
			}
			S.Link(FHNGraphBuilder::Result(Ge), Can);
		}
		else if (k == 1)
		{
			UK2Node_VariableGet* GetJump = S.Get(TEXT("IsJump"), -500, 0);
			UK2Node_CallFunction* Not = S.Call(UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), -250, 0);
			S.Link(S.Pin(GetJump, TEXT("IsJump")), S.Pin(Not, TEXT("A")));
			S.Link(FHNGraphBuilder::Result(Not), Can);
		}
		else
		{
			UK2Node_VariableGet* GetJump = S.Get(TEXT("IsJump"), -300, 0);
			S.Link(S.Pin(GetJump, TEXT("IsJump")), Can);
		}
	}

	return FinishBlueprint(BP);
}
