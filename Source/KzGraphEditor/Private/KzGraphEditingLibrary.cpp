// Copyright 2026 kirzo

#include "KzGraphEditingLibrary.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "KzEdGraph.h"
#include "KzEdGraphNode.h"
#include "KzEdGraphSchema.h"
#include "KzGraph.h"
#include "KzGraphEditorUtils.h"
#include "ScopedTransaction.h"
#include "UObject/Stack.h"

#define LOCTEXT_NAMESPACE "KzGraphEditingLibrary"

namespace
{
	/** Refuses the edit: the Python call or tool call that asked for it raises Why as its error. */
	bool Refuse(const FString& Why)
	{
		FFrame::KismetExecutionMessage(*Why, ELogVerbosity::Error);
		return false;
	}

	/** The asset's editor graph, made as opening the asset would when it has none. */
	UKzEdGraph* GetEdGraph(UKzGraph* Graph)
	{
		if (!Graph)
		{
			Refuse(TEXT("No graph given."));
			return nullptr;
		}

		if (!Graph->EdGraph)
		{
			UKzEdGraph::CreateFor(*Graph);
		}
		return Cast<UKzEdGraph>(Graph->EdGraph);
	}

	UEdGraphPin* FindPin(UKzEdGraphNode* Node, FName Name, EEdGraphPinDirection Direction)
	{
		if (!Node)
		{
			Refuse(TEXT("No node given."));
			return nullptr;
		}

		UEdGraphPin* Pin = Node->FindPin(Name, Direction);
		if (!Pin)
		{
			Refuse(FString::Printf(TEXT("%s has no %s named %s."), *Node->GetTitle().ToString(), Direction == EGPD_Output ? TEXT("output") : TEXT("input"), *Name.ToString()));
		}
		return Pin;
	}
}

TArray<UKzEdGraphNode*> UKzGraphEditingLibrary::GetNodes(UKzGraph* Graph)
{
	TArray<UKzEdGraphNode*> Nodes;
	if (const UKzEdGraph* EdGraph = GetEdGraph(Graph))
	{
		for (UEdGraphNode* Node : EdGraph->Nodes)
		{
			if (UKzEdGraphNode* KzNode = Cast<UKzEdGraphNode>(Node))
			{
				Nodes.Add(KzNode);
			}
		}
	}
	return Nodes;
}

UKzEdGraphNode* UKzGraphEditingLibrary::FindEntryNode(UKzGraph* Graph, FName Entry)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	// As opening the asset does.
	if (EdGraph->SyncRequiredEntries())
	{
		EdGraph->Compile();
	}

	for (UKzEdGraphNode* Node : GetNodes(Graph))
	{
		if (Node->Node.IsValid() && Node->Node.Get().GetEntryName() == Entry)
		{
			return Node;
		}
	}

	Refuse(FString::Printf(TEXT("%s has no entry named %s."), *Graph->GetName(), *Entry.ToString()));
	return nullptr;
}

TArray<FName> UKzGraphEditingLibrary::GetPinNames(UKzEdGraphNode* Node, bool bOutputs)
{
	TArray<FName> Names;
	if (!Node)
	{
		Refuse(TEXT("No node given."));
		return Names;
	}

	for (const UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin->Direction == (bOutputs ? EGPD_Output : EGPD_Input))
		{
			Names.Add(Pin->PinName);
		}
	}
	return Names;
}

TArray<UKzEdGraphNode*> UKzGraphEditingLibrary::GetLinkedNodes(UKzEdGraphNode* Node, FName Output)
{
	TArray<UKzEdGraphNode*> Nodes;
	const UEdGraphPin* Pin = FindPin(Node, Output, EGPD_Output);
	const UKzGraph* Asset = Pin ? KzGraphEditor::GetGraphAsset(Node->GetGraph()) : nullptr;
	if (!Asset)
	{
		return Nodes;
	}

	TArray<UEdGraphPin*> Targets;
	KzGraphEditor::GatherTargets(*Pin, Asset->GetFlow(), Targets);
	for (const UEdGraphPin* Target : Targets)
	{
		if (UKzEdGraphNode* Linked = Cast<UKzEdGraphNode>(Target->GetOwningNode()))
		{
			Nodes.AddUnique(Linked);
		}
	}
	return Nodes;
}

UKzEdGraphNode* UKzGraphEditingLibrary::AddNode(UKzGraph* Graph, UScriptStruct* NodeStruct, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	bool bTaken = false;
	UKzEdGraphSchema::ForEachNodeStruct(*Graph, [NodeStruct, &bTaken](const UScriptStruct* Struct) { bTaken |= Struct == NodeStruct; });
	if (!bTaken)
	{
		Refuse(FString::Printf(TEXT("%s takes no %s nodes."), *Graph->GetName(), NodeStruct ? *NodeStruct->GetName() : TEXT("null")));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNode", "Add Node"));
	EdGraph->Modify();
	UKzEdGraphNode* Node = UKzEdGraphSchema::CreateNode(*EdGraph, NodeStruct, FVector2f(Position), false);
	EdGraph->NotifyGraphChanged();
	return Node;
}

UKzEdGraphNode* UKzGraphEditingLibrary::AddNodeForAsset(UKzGraph* Graph, UObject* Asset, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	TInstancedStruct<FKzGraphNode> Made;
	if (!Asset || !Graph->MakeNodeForAsset(*Asset, Made) || !Made.IsValid())
	{
		Refuse(FString::Printf(TEXT("%s makes no node from %s."), *Graph->GetName(), *GetNameSafe(Asset)));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNodeForAsset", "Add Node From Asset"));
	EdGraph->Modify();
	UKzEdGraphNode* Node = UKzEdGraphSchema::CreateNode(*EdGraph, Made, FVector2f(Position), false);
	EdGraph->NotifyGraphChanged();
	return Node;
}

bool UKzGraphEditingLibrary::RemoveNode(UKzEdGraphNode* Node)
{
	UEdGraph* EdGraph = Node ? Node->GetGraph() : nullptr;
	if (!EdGraph)
	{
		return Refuse(TEXT("No node given."));
	}
	if (!Node->CanUserDeleteNode())
	{
		return Refuse(FString::Printf(TEXT("%s can't be removed."), *Node->GetTitle().ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("RemoveNode", "Remove Node"));
	EdGraph->Modify();
	Node->Modify();
	Node->DestroyNode();
	return true;
}

bool UKzGraphEditingLibrary::Link(UKzEdGraphNode* From, FName Output, UKzEdGraphNode* To, FName Input)
{
	// One refusal at a time: the first is the one the caller reads.
	UEdGraphPin* OutputPin = FindPin(From, Output, EGPD_Output);
	UEdGraphPin* InputPin = OutputPin ? FindPin(To, Input, EGPD_Input) : nullptr;
	if (!InputPin)
	{
		return false;
	}
	if (From->GetGraph() != To->GetGraph())
	{
		return Refuse(FString::Printf(TEXT("%s and %s are in different graphs."), *From->GetTitle().ToString(), *To->GetTitle().ToString()));
	}

	const UEdGraphSchema* Schema = From->GetSchema();
	const FPinConnectionResponse Response = Schema->CanCreateConnection(OutputPin, InputPin);
	if (Response.Response == CONNECT_RESPONSE_DISALLOW)
	{
		return Refuse(FString::Printf(TEXT("Can't link %s to %s: %s"), *From->GetTitle().ToString(), *To->GetTitle().ToString(), *Response.Message.ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("Link", "Link Pins"));
	return Schema->TryCreateConnection(OutputPin, InputPin);
}

bool UKzGraphEditingLibrary::Unlink(UKzEdGraphNode* From, FName Output, UKzEdGraphNode* To, FName Input)
{
	UEdGraphPin* OutputPin = FindPin(From, Output, EGPD_Output);
	UEdGraphPin* InputPin = OutputPin ? FindPin(To, Input, EGPD_Input) : nullptr;
	if (!InputPin)
	{
		return false;
	}
	if (!OutputPin->LinkedTo.Contains(InputPin))
	{
		return Refuse(FString::Printf(TEXT("%s isn't linked to %s."), *From->GetTitle().ToString(), *To->GetTitle().ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("Unlink", "Break Link"));
	From->GetSchema()->BreakSinglePinLink(OutputPin, InputPin);
	return true;
}

TArray<FKzValidationIssue> UKzGraphEditingLibrary::Compile(UKzGraph* Graph)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return {};
	}

	EdGraph->Compile();
	return EdGraph->GetCompileIssues();
}

#undef LOCTEXT_NAMESPACE