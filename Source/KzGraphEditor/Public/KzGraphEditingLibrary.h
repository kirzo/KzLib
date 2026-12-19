// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Core/KzValidationTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KzGraphEditingLibrary.generated.h"

class UKzEdGraphNode;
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
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<UKzEdGraphNode*> GetNodes(UKzGraph* Graph);

	/** The node of an entry, such as one of the inputs of a combo. Required entries the asset gained without being opened are made first. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* FindEntryNode(UKzGraph* Graph, FName Entry);

	/** The names of the node's outputs, or of its inputs. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<FName> GetPinNames(UKzEdGraphNode* Node, bool bOutputs);

	/** The nodes an output leads to, in link order, through reroutes and Go To nodes. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<UKzEdGraphNode*> GetLinkedNodes(UKzEdGraphNode* Node, FName Output);

	/** Adds a node of a struct the graph takes, with its corner at Position. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* AddNode(UKzGraph* Graph, UScriptStruct* NodeStruct, FVector2D Position);

	/** Adds the node an asset makes when dropped on the graph, such as an attack from an animation. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static UKzEdGraphNode* AddNodeForAsset(UKzGraph* Graph, UObject* Asset, FVector2D Position);

	/** Removes a node and its links, unless the user couldn't delete it either, such as a required entry. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool RemoveNode(UKzEdGraphNode* Node);

	/** Links an output to an input as dragging a wire would: a pin that takes a single link swaps its old one. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool Link(UKzEdGraphNode* From, FName Output, UKzEdGraphNode* To, FName Input);

	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static bool Unlink(UKzEdGraphNode* From, FName Output, UKzEdGraphNode* To, FName Input);

	/** Compiles the graph into its asset, as the editor's Compile does, and returns its problems: any error means it failed. Saving compiles too. */
	UFUNCTION(BlueprintCallable, Category = "KzGraph|Editing")
	static TArray<FKzValidationIssue> Compile(UKzGraph* Graph);
};