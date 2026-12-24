// Small helper for building Blueprint graphs from code (UE 4.8 editor APIs).

#pragma once

#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"

class FHNGraphBuilder
{
public:
	FHNGraphBuilder(UBlueprint* InBlueprint, UEdGraph* InGraph, int32& InErrors)
		: Blueprint(InBlueprint), Graph(InGraph), Errors(InErrors)
	{
		Schema = Graph->GetSchema();
	}

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	const UEdGraphSchema* Schema;
	int32& Errors;

	template <typename T>
	T* Begin(int32 X, int32 Y, FGraphNodeCreator<T>*& OutCreator)
	{
		OutCreator = new FGraphNodeCreator<T>(*Graph);
		T* Node = OutCreator->CreateNode(false);
		Node->NodePosX = X;
		Node->NodePosY = Y;
		return Node;
	}

	template <typename T>
	void End(FGraphNodeCreator<T>* Creator)
	{
		Creator->Finalize();
		delete Creator;
	}

	// A node that needs no setup before its pins are made
	template <typename T>
	T* Add(int32 X, int32 Y)
	{
		FGraphNodeCreator<T>* C;
		T* Node = Begin<T>(X, Y, C);
		End(C);
		return Node;
	}

	UK2Node_CallFunction* Call(UClass* Class, const TCHAR* Function, int32 X, int32 Y)
	{
		UFunction* Func = Class->FindFunctionByName(Function);
		if (!Func)
		{
			UE_LOG(LogTemp, Error, TEXT("Function %s::%s not found"), *Class->GetName(), Function);
			Errors++;
			return nullptr;
		}
		FGraphNodeCreator<UK2Node_CallFunction>* C;
		UK2Node_CallFunction* Node = Begin<UK2Node_CallFunction>(X, Y, C);
		Node->SetFromFunction(Func);
		End(C);
		return Node;
	}

	UK2Node_VariableGet* Get(FName Variable, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_VariableGet>* C;
		UK2Node_VariableGet* Node = Begin<UK2Node_VariableGet>(X, Y, C);
		Node->VariableReference.SetSelfMember(Variable);
		End(C);
		return Node;
	}

	UK2Node_VariableSet* Set(FName Variable, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_VariableSet>* C;
		UK2Node_VariableSet* Node = Begin<UK2Node_VariableSet>(X, Y, C);
		Node->VariableReference.SetSelfMember(Variable);
		End(C);
		return Node;
	}

	UK2Node_DynamicCast* CastTo(UClass* Class, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_DynamicCast>* C;
		UK2Node_DynamicCast* Node = Begin<UK2Node_DynamicCast>(X, Y, C);
		Node->TargetType = Class;
		End(C);
		return Node;
	}

	UK2Node_Event* OverrideEvent(UClass* Class, FName Event, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_Event>* C;
		UK2Node_Event* Node = Begin<UK2Node_Event>(X, Y, C);
		Node->EventReference.SetExternalMember(Event, Class);
		Node->bOverrideFunction = true;
		End(C);
		return Node;
	}

	UEdGraphPin* Pin(UEdGraphNode* Node, const FString& Name)
	{
		if (!Node)
		{
			Errors++;
			return nullptr;
		}
		UEdGraphPin* P = Node->FindPin(Name);
		if (!P)
		{
			UE_LOG(LogTemp, Error, TEXT("%s has no pin '%s'"), *Node->GetName(), *Name);
			Errors++;
		}
		return P;
	}

	// Pose pin of an anim graph node (the output, or the first pose input)
	static UEdGraphPin* PosePin(UEdGraphNode* Node, EEdGraphPinDirection Direction)
	{
		for (UEdGraphPin* P : Node->Pins)
		{
			if (P->Direction == Direction && P->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct)
			{
				UScriptStruct* S = Cast<UScriptStruct>(P->PinType.PinSubCategoryObject.Get());
				if (S && (S->GetName() == TEXT("PoseLink") || S->GetName() == TEXT("ComponentSpacePoseLink")))
				{
					return P;
				}
			}
		}
		return nullptr;
	}

	static UEdGraphPin* ExecIn(UEdGraphNode* Node) { return Node ? Node->FindPin(UEdGraphSchema_K2::PN_Execute) : nullptr; }
	static UEdGraphPin* Then(UEdGraphNode* Node) { return Node ? Node->FindPin(UEdGraphSchema_K2::PN_Then) : nullptr; }
	static UEdGraphPin* Result(UEdGraphNode* Node) { return Node ? Node->FindPin(UEdGraphSchema_K2::PN_ReturnValue) : nullptr; }
	static UEdGraphPin* Self(UEdGraphNode* Node) { return Node ? Node->FindPin(UEdGraphSchema_K2::PN_Self) : nullptr; }

	bool Link(UEdGraphPin* A, UEdGraphPin* B)
	{
		if (!A || !B)
		{
			UE_LOG(LogTemp, Error, TEXT("Missing pin for a link in %s"), *Graph->GetName());
			Errors++;
			return false;
		}
		if (!Schema->TryCreateConnection(A, B))
		{
			UE_LOG(LogTemp, Error, TEXT("Could not link %s.%s to %s.%s"), *A->GetOwningNode()->GetName(), *A->PinName,
				*B->GetOwningNode()->GetName(), *B->PinName);
			Errors++;
			return false;
		}
		return true;
	}
};
