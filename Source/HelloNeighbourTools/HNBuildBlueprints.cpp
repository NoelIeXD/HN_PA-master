// The game's Blueprints, rebuilt from the cooked classes (HNX): parent class, components (construction script nodes and
// their templates, inherited component overrides), variables with their flags, class defaults, and the event graphs of
// the Blueprints that have logic. Values are applied with the engine's own tagged-property loader.

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HnxFile.h"
#include "HNGraphBuilder.h"
#include "AssetRegistryModule.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/InheritableComponentHandler.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "K2Node_SwitchInteger.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_FunctionEntry.h"
#include "EdGraphUtilities.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNBlueprint, Log, All);

static UClass* FindGameClass(const TCHAR* Name)
{
	UClass* Class = FindObject<UClass>(nullptr, *(FString(TEXT("/Script/HelloNeighbour.")) + Name));
	checkf(Class, TEXT("Game class %s not found"), Name);
	return Class;
}

// ------------------------------------------------------------------------------------------------- pin types

static bool PinTypeOf(FHnxFile& Hnx, int32 PropIndex, FEdGraphPinType& Out, FString& Why)
{
	FHnxFile::FPropertyRecord R;
	if (!Hnx.PropertyRecord(PropIndex, R))
	{
		Why = TEXT("no property record");
		return false;
	}
	const UEdGraphSchema_K2* K2 = GetDefault<UEdGraphSchema_K2>();
	Out = FEdGraphPinType();
	if (R.Kind == TEXT("BoolProperty")) Out.PinCategory = K2->PC_Boolean;
	else if (R.Kind == TEXT("IntProperty")) Out.PinCategory = K2->PC_Int;
	else if (R.Kind == TEXT("FloatProperty")) Out.PinCategory = K2->PC_Float;
	else if (R.Kind == TEXT("NameProperty")) Out.PinCategory = K2->PC_Name;
	else if (R.Kind == TEXT("StrProperty")) Out.PinCategory = K2->PC_String;
	else if (R.Kind == TEXT("TextProperty")) Out.PinCategory = K2->PC_Text;
	else if (R.Kind == TEXT("ByteProperty"))
	{
		Out.PinCategory = K2->PC_Byte;
		Out.PinSubCategoryObject = R.Ref1 ? Hnx.Resolve(R.Ref1) : nullptr;
	}
	else if (R.Kind == TEXT("ObjectProperty") || R.Kind == TEXT("WeakObjectProperty"))
	{
		Out.PinCategory = K2->PC_Object;
		Out.PinSubCategoryObject = Hnx.Resolve(R.Ref1);
	}
	else if (R.Kind == TEXT("ClassProperty"))
	{
		Out.PinCategory = K2->PC_Class;
		Out.PinSubCategoryObject = Hnx.Resolve(R.Ref2);
	}
	else if (R.Kind == TEXT("InterfaceProperty"))
	{
		Out.PinCategory = K2->PC_Interface;
		Out.PinSubCategoryObject = Hnx.Resolve(R.Ref1);
	}
	else if (R.Kind == TEXT("StructProperty"))
	{
		Out.PinCategory = K2->PC_Struct;
		Out.PinSubCategoryObject = Hnx.Resolve(R.Ref1);
	}
	else if (R.Kind == TEXT("ArrayProperty"))
	{
		if (!PinTypeOf(Hnx, R.Ref1, Out, Why))
		{
			return false;
		}
		Out.bIsArray = true;
		return true;
	}
	else
	{
		Why = R.Kind;
		return false;
	}
	if ((Out.PinCategory == K2->PC_Object || Out.PinCategory == K2->PC_Class || Out.PinCategory == K2->PC_Struct || Out.PinCategory == K2->PC_Interface)
		&& !Out.PinSubCategoryObject.IsValid())
	{
		Why = TEXT("type not found");
		return false;
	}
	return true;
}

// ------------------------------------------------------------------------------------------------- jobs

struct FHNBlueprintJob
{
	int32 ClassIndex;
	int32 SuperIndex;
	TArray<int32> Properties;
	FString PackageName;
	FString AssetName;
	bool bWidget;
	UBlueprint* Blueprint;

	FHNBlueprintJob() : ClassIndex(0), SuperIndex(0), bWidget(false), Blueprint(nullptr) {}
};

static void RemoveAllNodes(UBlueprint* BP, UEdGraph* Graph)
{
	TArray<UEdGraphNode*> Existing = Graph->Nodes;
	for (UEdGraphNode* N : Existing)
	{
		FBlueprintEditorUtils::RemoveNode(BP, N, true);
	}
}

// Construction script nodes, their component templates and the inherited-component overrides
void UHNImportCommandlet::RebuildComponents(FHnxFile& Hnx, FHNBlueprintJob& Job, TSet<FName>& ComponentVariables)
{
	UBlueprint* BP = Job.Blueprint;
	USimpleConstructionScript* SCS = BP->SimpleConstructionScript;
	const int32 CookedSCS = Hnx.ObjectTag(Job.ClassIndex, TEXT("SimpleConstructionScript"));
	if (SCS && CookedSCS)
	{
		Hnx.SetResolved(CookedSCS, SCS);
		const int32 CookedRoot = Hnx.ObjectTag(CookedSCS, TEXT("DefaultSceneRootNode"));
		TArray<int32> Templates, Nodes;
		for (int32 n : Hnx.Children(CookedSCS))
		{
			if (!Hnx.Get(n)->ClassPath.EndsWith(TEXT(".SCS_Node")))
			{
				continue;
			}
			const int32 TemplateIdx = Hnx.ObjectTag(n, TEXT("ComponentTemplate"));
			const FString VarName = Hnx.NameTag(n, TEXT("VariableName"));
			USCS_Node* Node = nullptr;
			if (n == CookedRoot && SCS->GetDefaultSceneRootNode())
			{
				Node = SCS->GetDefaultSceneRootNode();
			}
			else
			{
				FHnxObject* T = Hnx.Get(TemplateIdx);
				UClass* CompClass = T ? FindObject<UClass>(nullptr, *T->ClassPath) : nullptr;
				if (!CompClass && T)
				{
					CompClass = LoadObject<UClass>(nullptr, *T->ClassPath);
				}
				if (!CompClass)
				{
					UE_LOG(LogHNBlueprint, Error, TEXT("%s: component class of %s not found"), *Job.AssetName, *VarName);
					Errors++;
					continue;
				}
				Node = SCS->CreateNode(CompClass, FName(*VarName));
			}
			Hnx.SetResolved(n, Node);
			if (TemplateIdx)
			{
				Hnx.SetResolved(TemplateIdx, Node->ComponentTemplate);
				Templates.Add(TemplateIdx);
			}
			Nodes.Add(n);
			ComponentVariables.Add(FName(*VarName));
		}
		for (int32 t : Templates)
		{
			Hnx.ApplyTags(t, Hnx.Get(t)->Resolved);
		}
		for (int32 n : Nodes)
		{
			Hnx.ApplyTags(n, Hnx.Get(n)->Resolved);
		}
		Hnx.ApplyTags(CookedSCS, SCS);
	}

	// components overridden from a parent Blueprint
	const int32 CookedICH = Hnx.ObjectTag(Job.ClassIndex, TEXT("InheritableComponentHandler"));
	if (CookedICH)
	{
		UInheritableComponentHandler* ICH = BP->GetInheritableComponentHandler(true);
		Hnx.SetResolved(CookedICH, ICH);
		TArray<TPair<int32, int32>> Records;
		Hnx.StructArrayElements(CookedICH, TEXT("Records"), Records);
		const FHnxObject& ICHObj = *Hnx.Get(CookedICH);
		for (const TPair<int32, int32>& Rec : Records)
		{
			TArray<FHnxTag> Tags;
			Hnx.ParseTags(ICHObj.Tags, Rec.Key, Rec.Value, Tags);
			const FHnxTag* TemplateTag = Hnx.FindTag(Tags, TEXT("ComponentTemplate"));
			const FHnxTag* KeyTag = Hnx.FindTag(Tags, TEXT("ComponentKey"));
			if (!TemplateTag || !KeyTag)
			{
				continue;
			}
			const int32 TemplateIdx = Hnx.Int32At(ICHObj.Tags, TemplateTag->ValueOffset);
			TArray<FHnxTag> KeyTags;
			Hnx.ParseTags(ICHObj.Tags, KeyTag->ValueOffset, KeyTag->ValueOffset + KeyTag->Size, KeyTags);
			const FHnxTag* OwnerTag = Hnx.FindTag(KeyTags, TEXT("OwnerClass"));
			const FHnxTag* VarTag = Hnx.FindTag(KeyTags, TEXT("VariableName"));
			UClass* OwnerClass = OwnerTag ? Cast<UClass>(Hnx.Resolve(Hnx.Int32At(ICHObj.Tags, OwnerTag->ValueOffset))) : nullptr;
			const FName VarName = VarTag ? FName(*Hnx.NameAt(ICHObj.Tags, VarTag->ValueOffset)) : NAME_None;
			UBlueprint* OwnerBP = OwnerClass ? Cast<UBlueprint>(OwnerClass->ClassGeneratedBy) : nullptr;
			USCS_Node* ParentNode = OwnerBP && OwnerBP->SimpleConstructionScript ? OwnerBP->SimpleConstructionScript->FindSCSNode(VarName) : nullptr;
			if (!ParentNode)
			{
				UE_LOG(LogHNBlueprint, Error, TEXT("%s: inherited component %s not found"), *Job.AssetName, *VarName.ToString());
				Errors++;
				continue;
			}
			UActorComponent* Override = ICH->CreateOverridenComponentTemplate(FComponentKey(ParentNode));
			if (Override)
			{
				Hnx.SetResolved(TemplateIdx, Override);
				Hnx.ApplyTags(TemplateIdx, Override);
			}
		}
	}
}

// Member variables of the Blueprint (the generated class lists them in reverse order of creation)
void UHNImportCommandlet::RebuildVariables(FHnxFile& Hnx, FHNBlueprintJob& Job, const TSet<FName>& ComponentVariables)
{
	UBlueprint* BP = Job.Blueprint;
	for (int32 k = Job.Properties.Num() - 1; k >= 0; k--)
	{
		const int32 PropIdx = Job.Properties[k];
		const FHnxObject* P = Hnx.Get(PropIdx);
		const FName Name(*P->Name);
		if (P->Name == TEXT("UberGraphFrame") || ComponentVariables.Contains(Name))
		{
			continue;
		}
		FEdGraphPinType Type;
		FString Why;
		if (!PinTypeOf(Hnx, PropIdx, Type, Why))
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("%s: variable %s has an unsupported type (%s)"), *Job.AssetName, *P->Name, *Why);
			Errors++;
			continue;
		}
		if (!FBlueprintEditorUtils::AddMemberVariable(BP, Name, Type))
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("%s: could not add variable %s"), *Job.AssetName, *P->Name);
			Errors++;
			continue;
		}
		FHnxFile::FPropertyRecord R;
		Hnx.PropertyRecord(PropIdx, R);
		const int32 VarIndex = FBlueprintEditorUtils::FindNewVariableIndex(BP, Name);
		if (VarIndex != INDEX_NONE)
		{
			FBPVariableDescription& Desc = BP->NewVariables[VarIndex];
			const uint64 Kept = CPF_Edit | CPF_BlueprintVisible | CPF_BlueprintReadOnly | CPF_Net | CPF_DisableEditOnTemplate | CPF_Transient |
				CPF_Config | CPF_DisableEditOnInstance | CPF_EditConst | CPF_SaveGame | CPF_RepNotify | CPF_Interp | CPF_NonTransactional;
			Desc.PropertyFlags = (Desc.PropertyFlags & ~Kept) | (R.Flags & Kept);
			if (!R.RepNotify.IsEmpty())
			{
				Desc.RepNotifyFunc = FName(*R.RepNotify);
			}
		}
	}
}

bool UHNImportCommandlet::CompileBlueprintChecked(UBlueprint* BP)
{
	FCompilerResultsLog Results;
	FKismetEditorUtilities::CompileBlueprint(BP, false, false, false, &Results);
	for (const TSharedRef<FTokenizedMessage>& Msg : Results.Messages)
	{
		if (Msg->GetSeverity() == EMessageSeverity::Error || Msg->GetSeverity() == EMessageSeverity::CriticalError)
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("%s: %s"), *BP->GetName(), *Msg->ToText().ToString());
		}
		else if (Msg->GetSeverity() == EMessageSeverity::Warning || Msg->GetSeverity() == EMessageSeverity::PerformanceWarning)
		{
			UE_LOG(LogHNBlueprint, Warning, TEXT("%s: %s"), *BP->GetName(), *Msg->ToText().ToString());
		}
	}
	if (BP->Status != BS_UpToDate && BP->Status != BS_UpToDateWithWarnings)
	{
		UE_LOG(LogHNBlueprint, Error, TEXT("%s did not compile (status %d)"), *BP->GetPathName(), (int32)BP->Status);
		Errors++;
		return false;
	}
	return true;
}

// Widget tree of a widget Blueprint: every widget and slot with its original class, name and values
void UHNImportCommandlet::RebuildWidgetTree(FHnxFile& Hnx, FHNBlueprintJob& Job)
{
	UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(Job.Blueprint);
	const int32 CookedTree = Hnx.ObjectTag(Job.ClassIndex, TEXT("WidgetTree"));
	if (!WBP || !CookedTree)
	{
		return;
	}
	Hnx.SetResolved(CookedTree, WBP->WidgetTree);
	// all objects below the cooked tree, outer first
	TArray<int32> Pending = Hnx.Children(CookedTree);
	TArray<int32> Created;
	while (Pending.Num() > 0)
	{
		const int32 i = Pending[0];
		Pending.RemoveAt(0);
		FHnxObject& O = *Hnx.Get(i);
		UObject* Outer = Hnx.Get(O.Outer)->Resolved;
		UClass* Class = FindObject<UClass>(nullptr, *O.ClassPath);
		if (!Outer || !Class)
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("%s: cannot create widget %s"), *Job.AssetName, *O.Path);
			Errors++;
			continue;
		}
		UObject* Obj = NewObject<UObject>(Outer, Class, FName(*O.Name), RF_Transactional);
		Hnx.SetResolved(i, Obj);
		Created.Add(i);
		Pending.Append(Hnx.Children(i));
	}
	for (int32 i : Created)
	{
		Hnx.ApplyTags(i, Hnx.Get(i)->Resolved);
	}
	Hnx.ApplyTags(CookedTree, WBP->WidgetTree);
}

int32 UHNImportCommandlet::BuildBlueprints(FHnxFile& Hnx)
{
	TArray<FHNBlueprintJob> Jobs;
	for (int32 i = 1; i <= Hnx.Objects.Num(); i++)
	{
		const FHnxObject& O = *Hnx.Get(i);
		const bool bBP = O.ClassPath == TEXT("/Script/Engine.BlueprintGeneratedClass");
		const bool bWidget = O.ClassPath == TEXT("/Script/UMG.WidgetBlueprintGeneratedClass");
		if (O.Kind != 1 || O.Outer != 0 || !(bBP || bWidget) || O.Path.StartsWith(TEXT("/Game/levels/")))
		{
			continue;
		}
		FHNBlueprintJob Job;
		Job.ClassIndex = i;
		Job.bWidget = bWidget;
		Hnx.ClassRecord(i, Job.SuperIndex, Job.Properties);
		O.Path.Split(TEXT("."), &Job.PackageName, nullptr);
		Job.AssetName = O.Name.EndsWith(TEXT("_C")) ? O.Name.LeftChop(2) : O.Name;
		Jobs.Add(Job);
	}

	// parents before children
	TArray<FHNBlueprintJob> Ordered;
	TSet<int32> Done;
	while (Ordered.Num() < Jobs.Num())
	{
		bool bProgress = false;
		for (const FHNBlueprintJob& J : Jobs)
		{
			if (Done.Contains(J.ClassIndex))
			{
				continue;
			}
			const FHnxObject* Super = Hnx.Get(J.SuperIndex);
			const bool bSuperPending = Super && Super->Kind == 1 && !Done.Contains(J.SuperIndex);
			if (!bSuperPending)
			{
				Ordered.Add(J);
				Done.Add(J.ClassIndex);
				bProgress = true;
			}
		}
		if (!bProgress)
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("Blueprint parent cycle"));
			Errors++;
			break;
		}
	}

	// pass 1: classes
	for (FHNBlueprintJob& Job : Ordered)
	{
		UClass* Parent = Cast<UClass>(Hnx.Resolve(Job.SuperIndex));
		if (!Parent)
		{
			UE_LOG(LogHNBlueprint, Error, TEXT("%s: parent class not found"), *Job.AssetName);
			Errors++;
			continue;
		}
		UPackage* Package = NewAssetPackage(Job.PackageName, Job.AssetName);
		UClass* BPClass = Job.bWidget ? UWidgetBlueprint::StaticClass() : UBlueprint::StaticClass();
		UClass* GenClass = Job.bWidget ? UWidgetBlueprintGeneratedClass::StaticClass() : UBlueprintGeneratedClass::StaticClass();
		UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(Parent, Package, FName(*Job.AssetName), BPTYPE_Normal, BPClass, GenClass, FName(TEXT("HNImport")));
		Job.Blueprint = BP;
		Hnx.SetResolved(Job.ClassIndex, BP->GeneratedClass);
		for (UEdGraph* Graph : BP->UbergraphPages)
		{
			RemoveAllNodes(BP, Graph);
		}
		TSet<FName> ComponentVariables;
		// components of parent Blueprints are not variables of this one either
		for (UClass* C = Parent; C; C = C->GetSuperClass())
		{
			if (UBlueprint* PBP = Cast<UBlueprint>(C->ClassGeneratedBy))
			{
				if (PBP->SimpleConstructionScript)
				{
					for (USCS_Node* N : PBP->SimpleConstructionScript->GetAllNodes())
					{
						ComponentVariables.Add(N->VariableName);
					}
				}
			}
		}
		RebuildComponents(Hnx, Job, ComponentVariables);
		RebuildVariables(Hnx, Job, ComponentVariables);
		if (Job.bWidget)
		{
			RebuildWidgetTree(Hnx, Job);
		}
		// the skeleton class must know the new variables and components before graph nodes reference them
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		BuildBlueprintGraphs(Hnx, Job);
		CompileBlueprintChecked(BP);
		// the generated class keeps the cooked class's identity for later references
		Hnx.SetResolved(Job.ClassIndex, BP->GeneratedClass);
	}

	// pass 2: class defaults (they can reference other Blueprints' classes), then save
	int32 Saved = 0;
	for (FHNBlueprintJob& Job : Ordered)
	{
		UBlueprint* BP = Job.Blueprint;
		if (!BP || !BP->GeneratedClass)
		{
			continue;
		}
		UObject* CDO = BP->GeneratedClass->GetDefaultObject();
		const FString CookedCDOPath = Job.PackageName + TEXT(".Default__") + Hnx.Get(Job.ClassIndex)->Name;
		const int32 CookedCDO = Hnx.FindIndex(CookedCDOPath);
		if (CookedCDO)
		{
			Hnx.SetResolved(CookedCDO, CDO);
			TArray<int32> Subs = Hnx.Children(CookedCDO);
			for (int32 s : Subs)
			{
				UObject* Sub = StaticFindObjectFast(UObject::StaticClass(), CDO, FName(*Hnx.Get(s)->Name));
				if (Sub)
				{
					Hnx.SetResolved(s, Sub);
				}
				else
				{
					UE_LOG(LogHNBlueprint, Warning, TEXT("%s: default subobject %s does not exist any more"), *Job.AssetName, *Hnx.Get(s)->Name);
				}
			}
			for (int32 s : Subs)
			{
				if (UObject* Sub = Hnx.Get(s)->Resolved)
				{
					Hnx.ApplyTags(s, Sub);
				}
			}
			Hnx.ApplyTags(CookedCDO, CDO);
			CDO->PostEditChange();
		}
		BP->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(BP);
		if (SaveAsset(BP))
		{
			Saved++;
			UE_LOG(LogHNBlueprint, Display, TEXT("Blueprint %s (parent %s): %d components, %d variables"), *BP->GetPathName(),
				*BP->ParentClass->GetName(), BP->SimpleConstructionScript ? BP->SimpleConstructionScript->GetAllNodes().Num() : 0, BP->NewVariables.Num());
		}
	}
	return Saved;
}

// ------------------------------------------------------------------------------------------------- event graphs

void UHNImportCommandlet::BuildBlueprintGraphs(FHnxFile& Hnx, FHNBlueprintJob& Job)
{
	UBlueprint* BP = Job.Blueprint;
	const FString& Name = Job.AssetName;
	if (BP->UbergraphPages.Num() == 0)
	{
		return;
	}
	UEdGraph* EventGraph = BP->UbergraphPages[0];
	FHNGraphBuilder G(BP, EventGraph, Errors);

	if (Name == TEXT("sosed_controller"))
	{
		// OnActionFinish: scripted steps by 'state': 0 = walk at 600 to (300, 4000, 100), 1 = clean the window; each step advances state
		UClass* Controller = FindGameClass(TEXT("SosedController"));
		UK2Node_Event* Finish = G.OverrideEvent(Controller, TEXT("OnActionFinish"), 0, 0);
		FGraphNodeCreator<UK2Node_SwitchInteger>* C;
		UK2Node_SwitchInteger* Switch = G.Begin<UK2Node_SwitchInteger>(250, 0, C);
		G.End(C);
		Switch->AddPinToSwitchNode();
		Switch->AddPinToSwitchNode();
		UK2Node_VariableGet* GetState = G.Get(TEXT("state"), 50, 120);
		UK2Node_CallFunction* Push = G.Call(Controller, TEXT("PushSpeed"), 550, -100);
		UK2Node_CallFunction* MakeVec = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 550, 60);
		UK2Node_CallFunction* Move = G.Call(Controller, TEXT("MoveToLocation"), 800, -100);
		UK2Node_CallFunction* Play = G.Call(Controller, TEXT("PlayAnim"), 800, 150);
		UK2Node_VariableGet* GetState2 = G.Get(TEXT("state"), 1000, 260);
		UK2Node_CallFunction* Add = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1200, 260);
		UK2Node_VariableSet* SetState = G.Set(TEXT("state"), 1400, 0);

		G.Link(G.Then(Finish), G.ExecIn(Switch));
		G.Link(G.Pin(GetState, TEXT("state")), Switch->GetSelectionPin());
		G.Link(G.Pin(Switch, TEXT("0")), G.ExecIn(Push));
		if (UEdGraphPin* P = G.Pin(Push, TEXT("speed"))) P->DefaultValue = TEXT("600.000000");
		if (UEdGraphPin* P = G.Pin(MakeVec, TEXT("X"))) P->DefaultValue = TEXT("300.000000");
		if (UEdGraphPin* P = G.Pin(MakeVec, TEXT("Y"))) P->DefaultValue = TEXT("4000.000000");
		if (UEdGraphPin* P = G.Pin(MakeVec, TEXT("Z"))) P->DefaultValue = TEXT("100.000000");
		G.Link(G.Then(Push), G.ExecIn(Move));
		G.Link(FHNGraphBuilder::Result(MakeVec), G.Pin(Move, TEXT("location")));
		G.Link(G.Then(Move), G.ExecIn(SetState));
		G.Link(G.Pin(Switch, TEXT("1")), G.ExecIn(Play));
		if (UEdGraphPin* P = G.Pin(Play, TEXT("animation")))
		{
			P->DefaultObject = LoadObject<UObject>(nullptr, TEXT("/Game/sosed/animations/neighbour_lowpoly_Anim_rig_Window_cleanin.neighbour_lowpoly_Anim_rig_Window_cleanin"));
		}
		G.Link(G.Then(Play), G.ExecIn(SetState));
		G.Link(G.Pin(GetState2, TEXT("state")), G.Pin(Add, TEXT("A")));
		if (UEdGraphPin* P = G.Pin(Add, TEXT("B"))) P->DefaultValue = TEXT("1");
		G.Link(FHNGraphBuilder::Result(Add), G.Pin(SetState, TEXT("state")));
	}
	else if (Name == TEXT("garage_door"))
	{
		// an overlap event with nothing connected
		G.OverrideEvent(AActor::StaticClass(), TEXT("ReceiveActorBeginOverlap"), 0, 0);
	}
	else if (Name == TEXT("flickering_light"))
	{
		// Tick: wait a random 0..1 s, then toggle the light (latent: only one delay runs at a time). BeginPlay: nothing.
		G.OverrideEvent(AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, -150);
		UK2Node_Event* Tick = G.OverrideEvent(AActor::StaticClass(), TEXT("ReceiveTick"), 0, 0);
		UK2Node_CallFunction* Random = G.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), 200, 120);
		UK2Node_CallFunction* Delay = G.Call(UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 450, 0);
		UK2Node_VariableGet* Light = G.Get(TEXT("PointLight"), 500, 160);
		UK2Node_CallFunction* Toggle = G.Call(USceneComponent::StaticClass(), TEXT("ToggleVisibility"), 750, 0);
		if (UEdGraphPin* P = G.Pin(Random, TEXT("Min"))) P->DefaultValue = TEXT("0.000000");
		if (UEdGraphPin* P = G.Pin(Random, TEXT("Max"))) P->DefaultValue = TEXT("1.000000");
		G.Link(G.Then(Tick), G.ExecIn(Delay));
		G.Link(FHNGraphBuilder::Result(Random), G.Pin(Delay, TEXT("Duration")));
		G.Link(G.Then(Delay), G.ExecIn(Toggle));
		G.Link(G.Pin(Light, TEXT("PointLight")), FHNGraphBuilder::Self(Toggle));
	}
	else if (Name == TEXT("sky_sphere"))
	{
		BuildSkySphereGraphs(Hnx, Job);
	}
}

// sky_sphere (child of the engine's BP_Sky_Sphere): Tick reads the lighting preset of the current phase from the game
// mode when its index changes, copies it into the sky sphere's variables and calls UpdateMaterial. UpdateMaterial is
// the engine sky sphere's construction-script body after the dynamic material is made (the game copied those nodes
// into a function); it is rebuilt the same way, by copying the nodes from the parent Blueprint.
void UHNImportCommandlet::BuildSkySphereGraphs(FHnxFile& Hnx, FHNBlueprintJob& Job)
{
	UBlueprint* BP = Job.Blueprint;
	UBlueprint* SkyBP = Cast<UBlueprint>(BP->ParentClass->ClassGeneratedBy);
	UEdGraph* ParentCS = SkyBP ? FBlueprintEditorUtils::FindUserConstructionScript(SkyBP) : nullptr;
	if (!ParentCS)
	{
		UE_LOG(LogHNBlueprint, Error, TEXT("sky_sphere: parent construction script not found"));
		Errors++;
		return;
	}

	// ---- UpdateMaterial
	UEdGraph* Func = FBlueprintEditorUtils::CreateNewGraph(BP, TEXT("UpdateMaterial"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, Func, true, nullptr);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	UK2Node_FunctionEntry* Entry = nullptr;
	{
		TArray<UK2Node_FunctionEntry*> Entries;
		Func->GetNodesOfClass(Entries);
		Entry = Entries.Num() ? Entries[0] : nullptr;
	}
	// nodes of the parent construction script except its entry and the material creation
	TSet<UObject*> ToCopy;
	UEdGraphNode* FirstAfterCreate = nullptr;
	for (UEdGraphNode* N : ParentCS->Nodes)
	{
		if (N->IsA<UK2Node_FunctionEntry>())
		{
			continue;
		}
		if (UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(N))
		{
			if (Call->GetTargetFunction() && Call->GetTargetFunction()->GetFName() == TEXT("CreateDynamicMaterialInstance"))
			{
				continue;
			}
		}
		if (UK2Node_VariableSet* Set = Cast<UK2Node_VariableSet>(N))
		{
			if (Set->GetVarName() == TEXT("Sky material"))
			{
				if (UEdGraphPin* Then = FHNGraphBuilder::Then(Set))
				{
					if (Then->LinkedTo.Num() == 1)
					{
						FirstAfterCreate = Then->LinkedTo[0]->GetOwningNode();
					}
				}
				continue;
			}
		}
		if (UK2Node_VariableGet* Get = Cast<UK2Node_VariableGet>(N))
		{
			if (Get->GetVarName() == TEXT("Sky Sphere mesh"))
			{
				continue;
			}
		}
		ToCopy.Add(N);
	}
	FString Text;
	FEdGraphUtilities::ExportNodesToText(ToCopy, Text);
	TSet<UEdGraphNode*> Pasted;
	FEdGraphUtilities::ImportNodesFromText(Func, Text, Pasted);
	// the pasted copy of the first node after the material creation (the "Refresh material" branch)
	UEdGraphNode* First = nullptr;
	for (UEdGraphNode* N : Pasted)
	{
		if (FirstAfterCreate && N->GetClass() == FirstAfterCreate->GetClass() && N->NodePosX == FirstAfterCreate->NodePosX && N->NodePosY == FirstAfterCreate->NodePosY)
		{
			First = N;
		}
	}
	FHNGraphBuilder F(BP, Func, Errors);
	if (Entry && First)
	{
		Entry->NodePosX = First->NodePosX - 300;
		Entry->NodePosY = First->NodePosY;
		F.Link(FHNGraphBuilder::Then(Entry), FHNGraphBuilder::ExecIn(First));
	}
	else
	{
		UE_LOG(LogHNBlueprint, Error, TEXT("sky_sphere: could not wire UpdateMaterial"));
		Errors++;
	}

	// ---- event graph
	UClass* ModeClass = FindGameClass(TEXT("ModeGameplay"));
	UScriptStruct* LightingStruct = FindObject<UScriptStruct>(nullptr, TEXT("/Script/HelloNeighbour.Lighting"));
	FHNGraphBuilder G(BP, BP->UbergraphPages[0], Errors);
	UK2Node_Event* Tick = G.OverrideEvent(AActor::StaticClass(), TEXT("ReceiveTick"), 0, 0);
	UK2Node_VariableGet* Mode1 = G.Get(TEXT("ModeGameplay"), 0, 150);
	UK2Node_CallFunction* IsNone = G.Call(UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"), 200, 150);
	UK2Node_IfThenElse* Branch1 = G.Add<UK2Node_IfThenElse>(400, 0);
	UK2Node_CallFunction* GetMode = G.Call(UGameplayStatics::StaticClass(), TEXT("GetGameMode"), 600, 200);
	UK2Node_DynamicCast* AsMode = G.CastTo(ModeClass, 850, 0);
	UK2Node_VariableSet* SetMode = G.Set(TEXT("ModeGameplay"), 1150, 0);
	UK2Node_VariableGet* Mode2 = G.Get(TEXT("ModeGameplay"), 1300, 250);
	UK2Node_CallFunction* GetIndex = G.Call(ModeClass, TEXT("GetLightingIndex"), 1450, 100);
	UK2Node_VariableGet* GetLightIdx = G.Get(TEXT("lightIndex"), 1500, 300);
	UK2Node_CallFunction* NotEq = G.Call(UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 1750, 250);
	UK2Node_IfThenElse* Branch2 = G.Add<UK2Node_IfThenElse>(1950, 100);
	UK2Node_VariableSet* SetIdx = G.Set(TEXT("lightIndex"), 2150, 100);
	UK2Node_VariableGet* Mode3 = G.Get(TEXT("ModeGameplay"), 2200, 300);
	UK2Node_CallFunction* GetLighting = G.Call(ModeClass, TEXT("GetLighting"), 2400, 100);
	FGraphNodeCreator<UK2Node_BreakStruct>* BC;
	UK2Node_BreakStruct* Break = G.Begin<UK2Node_BreakStruct>(2650, 300, BC);
	Break->StructType = LightingStruct;
	G.End(BC);

	G.Link(G.Pin(Mode1, TEXT("ModeGameplay")), G.Pin(IsNone, TEXT("A")));
	G.Link(G.Then(Tick), G.ExecIn(Branch1));
	G.Link(FHNGraphBuilder::Result(IsNone), Branch1->GetConditionPin());
	G.Link(Branch1->GetThenPin(), G.ExecIn(AsMode));
	G.Link(FHNGraphBuilder::Result(GetMode), AsMode->GetCastSourcePin());
	G.Link(AsMode->GetValidCastPin(), G.ExecIn(SetMode));
	G.Link(AsMode->GetCastResultPin(), G.Pin(SetMode, TEXT("ModeGameplay")));
	G.Link(G.Then(SetMode), G.ExecIn(GetIndex));
	G.Link(Branch1->GetElsePin(), G.ExecIn(GetIndex));
	G.Link(G.Pin(Mode2, TEXT("ModeGameplay")), FHNGraphBuilder::Self(GetIndex));
	G.Link(G.Pin(GetLightIdx, TEXT("lightIndex")), G.Pin(NotEq, TEXT("A")));
	G.Link(FHNGraphBuilder::Result(GetIndex), G.Pin(NotEq, TEXT("B")));
	G.Link(G.Then(GetIndex), G.ExecIn(Branch2));
	G.Link(FHNGraphBuilder::Result(NotEq), Branch2->GetConditionPin());
	G.Link(Branch2->GetThenPin(), G.ExecIn(SetIdx));
	G.Link(FHNGraphBuilder::Result(GetIndex), G.Pin(SetIdx, TEXT("lightIndex")));
	G.Link(G.Then(SetIdx), G.ExecIn(GetLighting));
	G.Link(G.Pin(Mode3, TEXT("ModeGameplay")), FHNGraphBuilder::Self(GetLighting));
	G.Link(FHNGraphBuilder::Result(GetLighting), G.Pin(Break, TEXT("Lighting")));

	struct FCopy { const TCHAR* Var; const TCHAR* Member; };
	const FCopy Copies[] = {
		{ TEXT("Colors determined by sun position"), TEXT("skySphereBySunPosition") },
		{ TEXT("Sun brightness"), TEXT("skySphereSunBrightness") },
		{ TEXT("Cloud speed"), TEXT("skySphereCloudSpeed") },
		{ TEXT("Cloud opacity"), TEXT("skySphereCloudOpacity") },
		{ TEXT("Stars brightness"), TEXT("skySphereStarsBrightness") },
		{ TEXT("Sun height"), TEXT("skySphereSunHeight") },
		{ TEXT("Horizon Falloff"), TEXT("skySphereHorizonFalloff") },
		{ TEXT("Zenith Color"), TEXT("skySphereZenitColor") },
		{ TEXT("Horizon color"), TEXT("skySphereHorizonColor") },
		{ TEXT("Cloud color"), TEXT("skySphereCloudColor") },
		{ TEXT("Overall Color"), TEXT("skySphereOverallColor") },
	};
	UEdGraphPin* Exec = G.Then(GetLighting);
	int32 X = 2950;
	for (const FCopy& C : Copies)
	{
		UK2Node_VariableSet* Set = G.Set(C.Var, X, 100);
		X += 250;
		G.Link(Exec, G.ExecIn(Set));
		G.Link(G.Pin(Break, C.Member), G.Pin(Set, C.Var));
		Exec = G.Then(Set);
	}
	FGraphNodeCreator<UK2Node_CallFunction>* UC;
	UK2Node_CallFunction* Update = G.Begin<UK2Node_CallFunction>(X, 100, UC);
	Update->FunctionReference.SetSelfMember(TEXT("UpdateMaterial"));
	G.End(UC);
	G.Link(Exec, G.ExecIn(Update));
}
