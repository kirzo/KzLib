// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Core/KzValidationTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KzGraphEditingLibrary.generated.h"

class UKzEdGraphNode;
class UKzEdGraphNodeBase;
class UKzEdGraphNode_GoTo;
class UKzEdGraphNode_Label;
class UKzEdGraphNode_Reroute;
class UKzGraph;

/**
 * Builds and reads graph assets from Python or Editor Utility Blueprints, through the graph's schema, so the same rules hold as with the mouse.
 * Pins are named by their node and their name. Each call is an undo step of its own; a transaction around several undoes them as one.
 * A refused edit returns null or false and raises a script error saying why, which Python raises as an exception.
 */
UCLASS()
class KZGRAPHEDITOR_API UKzGraphEditingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Every node but the comments: reroutes, Labels and Go To nodes too. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<UKzEdGraphNodeBase*> GetNodes(UKzGraph* Graph);

	/** The node of an entry, such as one of the inputs of a combo. Required entries the asset gained without being opened are made first. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* FindEntryNode(UKzGraph* Graph, FName Entry);

	/** The names of the node's outputs, or of its inputs. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<FName> GetPinNames(UKzEdGraphNodeBase* Node, bool bOutputs);

	/** The nodes an output leads to, in link order, through reroutes and Go To nodes. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<UKzEdGraphNode*> GetLinkedNodes(UKzEdGraphNodeBase* Node, FName Output);

	/** Adds a node of a struct the graph takes, with its corner at Position. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* AddNode(UKzGraph* Graph, UScriptStruct* NodeStruct, FVector2D Position);

	/** Adds the node an asset makes when dropped on the graph, such as an attack from an animation. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* AddNodeForAsset(UKzGraph* Graph, UObject* Asset, FVector2D Position);

	/** Adds a dot to bend a wire through: link the output to it, and it to the input. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode_Reroute* AddReroute(UKzGraph* Graph, FVector2D Position);

	/** Adds a place Go To nodes lead to, with a name no other Label or Entry has. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode_Label* AddLabel(UKzGraph* Graph, FName Name, FVector2D Position);

	/** Adds a node that leads on to a Label or an Entry with no wire across the graph. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode_GoTo* AddGoTo(UKzGraph* Graph, FName Target, FVector2D Position);

	/** Lines the links between the nodes up along the graph's flow, as selecting them and pressing Q does. The graph has to be on screen in its editor. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool StraightenConnections(UKzGraph* Graph, const TArray<UKzEdGraphNodeBase*>& Nodes);

	/** Removes a node and its links, unless the user couldn't delete it either, such as a required entry. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool RemoveNode(UKzEdGraphNodeBase* Node);

	/** Links an output to an input as dragging a wire would: a pin that takes a single link swaps its old one. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool Link(UKzEdGraphNodeBase* From, FName Output, UKzEdGraphNodeBase* To, FName Input);

	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool Unlink(UKzEdGraphNodeBase* From, FName Output, UKzEdGraphNodeBase* To, FName Input);

	/** Compiles the graph into its asset, as the editor's Compile does, and returns its problems: any error means it failed. Saving compiles too. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<FKzValidationIssue> Compile(UKzGraph* Graph);
};