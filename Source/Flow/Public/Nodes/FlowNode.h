// Copyright https://github.com/MothCocoon/FlowGraph/graphs/contributors
#pragma once

#include "EdGraph/EdGraphNode.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/TextProperty.h"
#include "VisualLogger/VisualLoggerDebugSnapshotInterface.h"

#include "FlowNodeBase.h"
#include "FlowTypes.h"
#include "Interfaces/FlowDataPinValueSupplierInterface.h"
#include "Nodes/FlowPin.h"
#include "Types/FlowArray.h"
#include "Types/FlowAutoDataPinsWorkingData.h"
#include "Types/FlowPinConnectionChange.h"
#include "FlowNode.generated.h"

struct FFlowNodeSaveData;
struct FFlowPreloadHelper;

/**
 * A Flow Node is UObject-based node designed to handle entire gameplay feature within single node.
 */
UCLASS(Abstract, Blueprintable, HideCategories = Object)
class FLOW_API UFlowNode : public UFlowNodeBase
						 , public IFlowDataPinValueSupplierInterface
						 , public IVisualLoggerDebugSnapshotInterface
{
	GENERATED_BODY()

public:
	UFlowNode();

	friend class SFlowGraphNode;
	friend class UFlowAsset;
	friend class UFlowGraphNode;
	friend class UFlowNodeAddOn;
	friend class SFlowInputPinHandle;
	friend class SFlowOutputPinHandle;

//////////////////////////////////////////////////////////////////////////
// Node

#if WITH_EDITORONLY_DATA

protected:
	UPROPERTY()
	TArray<TSubclassOf<UFlowAsset>> AllowedAssetClasses;

	UPROPERTY()
	TArray<TSubclassOf<UFlowAsset>> DeniedAssetClasses;
#endif

public:
	// UFlowNodeBase
	virtual UFlowNode* GetFlowNodeSelfOrOwner() override { return this; }
	virtual bool IsSupportedInputPinName(const FName& PinName) const override;
	// --

#if WITH_EDITOR
	/* Set up UFlowNodeBase when being opened for edit in the editor. */
	virtual void SetupForEditing(UEdGraphNode& EdGraphNode) override;

	/**
	* Editor-only: ensure any editor-time parent pointers are correctly set for this node and any child AddOns.
	* Goal: AddOns always have a valid FlowNode pointer while being edited (creation/paste/undo/reconstruct/open).
	* Safe to call repeatedly.
	*/
	virtual void EnsureAddOnFlowNodePointersForEditor();
#endif

public:
	// UObject
	virtual void PostLoad() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	// --

#if WITH_EDITOR
	// UObject
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	// --
#endif

public:
	/* Returns a random seed suitable for this flow node,
	 * by default based on the node Guid,
	 * but may be overridden in subclasses to supply some other value. */
	virtual int32 GetRandomSeed() const override { return GetTypeHash(NodeGuid); }

public:
	virtual bool CanFinishGraph() const { return K2_CanFinishGraph(); }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "FlowNode")
	TArray<EFlowSignalMode> AllowedSignalModes = {EFlowSignalMode::Enabled, EFlowSignalMode::Disabled, EFlowSignalMode::PassThrough};

	/* If enabled, signal will pass through node without calling ExecuteInput().
	 * Designed to handle patching already released games. */
	UPROPERTY()
	EFlowSignalMode SignalMode = EFlowSignalMode::Enabled;

public:
	EFlowSignalMode GetSignalMode() const { return SignalMode; }

	/**
	 * Changes the node's signal mode at runtime.
	 *
	 * Only works on a runtime flow instance (not the asset template) and only in a game world.
	 * The change affects future input activations; it does not interrupt a node that is already active.
	 * Returns false if the mode is unchanged, not allowed by AllowedSignalModes, or the node is not a runtime instance.
	 */
	UFUNCTION(BlueprintCallable, Category = "FlowNode")
	bool SetSignalMode(EFlowSignalMode NewSignalMode);

//////////////////////////////////////////////////////////////////////////
// All created pins (default, class-specific and added by user)

public:
	static FFlowPin DefaultInputPin;
	static FFlowPin DefaultOutputPin;

protected:
	/* Class-specific and user-added inputs. */
	UPROPERTY(EditDefaultsOnly, Category = "FlowNode")
	TArray<FFlowPin> InputPins = {DefaultInputPin};

	/* Class-specific and user-added outputs. */
	UPROPERTY(EditDefaultsOnly, Category = "FlowNode")
	TArray<FFlowPin> OutputPins = {DefaultOutputPin};

	void AddInputPins(const TArray<FFlowPin>& Pins);
	void AddOutputPins(const TArray<FFlowPin>& Pins);

#if WITH_EDITOR
	/* Utility function to rebuild a pin array in editor (either InputPins or OutputPins, passed as InOutPins)
	 * returns true if the InOutPins array was rebuilt. */
	bool RebuildPinArray(const TArray<FName>& NewPinNames, TArray<FFlowPin>& InOutPins, const FFlowPin& DefaultPin);
	bool RebuildPinArray(const TArray<FFlowPin>& NewPins, TArray<FFlowPin>& InOutPins, const FFlowPin& DefaultPin);
#endif

	/* Always use default range for nodes with user-created outputs i.e. Execution Sequence. */
	void SetNumberedInputPins(const uint8 FirstNumber = 0, const uint8 LastNumber = 1);
	void SetNumberedOutputPins(const uint8 FirstNumber = 0, const uint8 LastNumber = 1);

	uint8 CountNumberedInputs() const;
	uint8 CountNumberedOutputs() const;

public:
	UFUNCTION(BlueprintPure, Category = "FlowNode")
	const TArray<FFlowPin>& GetInputPins() const { return InputPins; }

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	const TArray<FFlowPin>& GetOutputPins() const { return OutputPins; }

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	TArray<FName> GetInputNames() const;

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	TArray<FName> GetOutputNames() const;

#if WITH_EDITOR
	// IFlowContextPinSupplierInterface
	virtual bool SupportsContextPins() const override;
	virtual TArray<FFlowPin> GetContextInputs() const override;
	virtual TArray<FFlowPin> GetContextOutputs() const override;
	// --

	virtual bool CanUserAddInput() const;
	virtual bool CanUserAddOutput() const;

	void RemoveUserInput(const FName& PinName);
	void RemoveUserOutput(const FName& PinName);

	virtual void GetCatalogPins(TArray<FFlowPin>& OutInputPins, TArray<FFlowPin>& OutOutputPins) const override;
#endif

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Can Finish Graph"))
	bool K2_CanFinishGraph() const;

	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Can User Add Input"))
	bool K2_CanUserAddInput() const;

	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Can User Add Output"))
	bool K2_CanUserAddOutput() const;

//////////////////////////////////////////////////////////////////////////
// Connections to other nodes

protected:
	/* Map input/outputs to the connected node and input pin. */
	UPROPERTY()
	TMap<FName, FConnectedPin> Connections;

public:
#if WITH_EDITOR
	void SetConnections(const TMap<FName, FConnectedPin>& InConnections);
#endif

	FConnectedPin GetConnection(const FName OutputName) const { return Connections.FindRef(OutputName); }

	UFUNCTION(BlueprintPure, Category= "FlowNode")
	TSet<UFlowNode*> GatherConnectedNodes() const;

	FName GetPinConnectedToNode(const FGuid& OtherNodeGuid);

	UFUNCTION(BlueprintPure, Category= "FlowNode")
	bool IsInputConnected(const FName& PinName, bool bErrorIfPinNotFound = true) const;

	UFUNCTION(BlueprintPure, Category= "FlowNode")
	bool IsOutputConnected(const FName& PinName, bool bErrorIfPinNotFound = true) const;

	// Preferred signatures for:
	// - exec output pins
	// - data input pins
	// ... otherwise use the array signatures below
	bool FindFirstInputPinConnection(const FName& PinName, bool bErrorIfPinNotFound, FConnectedPin& FirstConnectedPin) const;
	bool FindFirstOutputPinConnection(const FName& PinName, bool bErrorIfPinNotFound, FConnectedPin& FirstConnectedPin) const;
	bool FindFirstInputPinConnection(const FFlowPin& FlowPin, FConnectedPin& FirstConnectedPin) const;
	bool FindFirstOutputPinConnection(const FFlowPin& FlowPin, FConnectedPin& FirstConnectedPin) const;

	// Preferred signatures for:
	// - exec input pins
	// - data output pins
	// - cases where you do not need the connection info (with ConnectedPins == nullptr)
	// ... otherwise use the non-array signatures above
	bool FindInputPinConnections(const FName& PinName, bool bErrorIfPinNotFound, TArray<FConnectedPin>* ConnectedPins = nullptr) const;
	bool FindOutputPinConnections(const FName& PinName, bool bErrorIfPinNotFound, TArray<FConnectedPin>* ConnectedPins = nullptr) const;
	bool FindInputPinConnections(const FFlowPin& FlowPin, TArray<FConnectedPin>* ConnectedPins = nullptr) const;
	bool FindOutputPinConnections(const FFlowPin& FlowPin, TArray<FConnectedPin>* ConnectedPins = nullptr) const;

	FFlowPin* FindInputPinByName(const FName& PinName);
	FFlowPin* FindOutputPinByName(const FName& PinName);
	const FFlowPin* FindInputPinByName(const FName& PinName) const { return const_cast<UFlowNode*>(this)->FindInputPinByName(PinName); }
	const FFlowPin* FindOutputPinByName(const FName& PinName) const { return const_cast<UFlowNode*>(this)->FindOutputPinByName(PinName); }

	static void RecursiveFindNodesByClass(UFlowNode* Node, const TSubclassOf<UFlowNode> Class, uint8 Depth, TArray<UFlowNode*>& OutNodes);

protected:
	/* Slow and fast lookup functions, based on whether we are proactively caching the connections for quick lookup
	 * in the Connections array (by PinCategory). */
	bool FindConnectedNodeForPinCached(const FName& FlowPinName, FConnectedPin& ConnectedPin) const;
	bool FindConnectedNodeForPinUncached(const FName& FlowPinName, TArray<FConnectedPin>* ConnectedPins = nullptr) const;

	/* Helper templates for Find*PinConnection* functions */
	template <bool bExecIsCached>
	bool FindFirstPinConnection(const FFlowPin& FlowPin, const TArray<FFlowPin>& FlowPinArray, FConnectedPin& FirstConnectedPin) const;
	template <bool bExecIsCached>
	bool FindPinConnections(const FFlowPin& FlowPin, const TArray<FFlowPin>& FlowPinArray, TArray<FConnectedPin>* ConnectedPins) const;

	/* Return all connections to a Pin this Node knows about.
	 * Connections are only stored on one of the Nodes they connect depending on pin type.
	 * As such, this function may not return anything even if the Node is connected to the Pin.
	 * Use UFlowAsset::GetAllPinsConnectedToPin() to do a guaranteed find of all Connections. */
	TArray<FConnectedPin> GetKnownConnectionsToPin(const FConnectedPin& Pin) const;

#if WITH_EDITOR
	static void BuildConnectionChangeList(
		const UFlowAsset& FlowAsset,
		const TMap<FName, FConnectedPin>& OldConnections,
		const TMap<FName, FConnectedPin>& NewConnections,
		TArray<FFlowPinConnectionChange>& OutChanges);

	/* Broadcasts OnEditorPinConnectionsChanged to this node and all AddOns */
	void BroadcastEditorPinConnectionsChanged(const TArray<FFlowPinConnectionChange>& Changes);
#endif

//////////////////////////////////////////////////////////////////////////
// Data Pins

public:
	using TFlowPinValueSupplierDataArray = FlowArray::TInlineArray<FFlowPinValueSupplierData, 4>;

	/* Map for PinName to Property supplier for non-trivial data pin property lookups.
	 * Non-trivial means a different pin name from its property source, or a non-zero property owner object index.
	 * See TryGatherPropertyOwnersAndPopulateResult(). */
	UPROPERTY()
	TMap<FName, FFlowPinPropertySource> MapDataPinNameToPropertySource;

#if WITH_EDITORONLY_DATA
protected:
	UPROPERTY(VisibleDefaultsOnly, AdvancedDisplay, Category = "FlowNode", meta = (GetByRef))
	TArray<FFlowPin> AutoInputDataPins;

	UPROPERTY(VisibleDefaultsOnly, AdvancedDisplay, Category = "FlowNode", meta = (GetByRef))
	TArray<FFlowPin> AutoOutputDataPins;
#endif

#if WITH_EDITOR
public:
	bool TryUpdateAutoDataPins();
#endif

	// IFlowDataPinValueSupplierInterface
public:
	virtual FFlowDataPinResult TrySupplyDataPin(const FName PinName) const override;

protected:
	/* Helper for TryGetFlowDataPinSupplierDatasForPinName(). */
	static void TryAddSupplierDataToArray(const FFlowPinValueSupplierData& InOutSupplierData, TFlowPinValueSupplierDataArray& InOutPinValueSupplierDatas);

public:
	/* Advanced helper for TrySupplyDataPin, which can be overridden in subclasses to provide additional or replacement object(s)
	 * for sourcing the properties for the given pin name. These objects will have PopulateResult called on them.
	 * This function is used for cases like ExecuteComponent. */
	virtual void GatherDataPinValueOwnerCollection(FFlowDataPinValueOwnerCollection& ValueOwnerCollection) const;

	bool TryGatherPropertyOwnersAndPopulateResult(
		const FName& PinName,
		const FFlowPinType& DataPinType,
		const FFlowPin& FlowPin,
		FFlowDataPinResult& OutSuppliedResult) const;

	bool TryGetFlowDataPinSupplierDatasForPinName(const FName& PinName, TFlowPinValueSupplierDataArray& InOutPinValueSupplierDatas) const;


//////////////////////////////////////////////////////////////////////////
// Data validation

protected:
	static FString MissingIdentityTag;
	static FString MissingNotifyTag;
	static FString MissingClass;
	static FString NoActorsFound;

#if WITH_EDITOR
protected:
	virtual EDataValidationResult ValidateNode() override;
	void ValidateFlowPinArrayIsUnique(const TArray<FFlowPin>& FlowPins, TSet<FName>& InOutUniquePinNames, EDataValidationResult& InOutResult);
#endif

//////////////////////////////////////////////////////////////////////////
// Executing node instance

protected:
#if !UE_BUILD_SHIPPING
	TMap<FName, FPinRecordBuffer> InputRecords;
	TMap<FName, FPinRecordBuffer> OutputRecords;
#endif
	
	/* True, if this node or any of its AddOns has a custom property marked as UPROPERTY(Replicated). */
	bool bHasReplicatedProperties = false;

	virtual bool ShouldReplicateProperties() const { return true; }

public:
	// IFlowCoreExecutableInterface
	virtual void InitializeInstance() override;
	virtual void DeinitializeInstance() override;

	virtual void OnActivate() override;
	virtual void Cleanup() override;
	virtual void ExecuteInput(const FName& PinName) override;
	// --

	/* Reports the route broken, if the node finishes without triggering OutputPinName. */
	void TriggerFastForwardInput(const FName& PinName, const FName& OutputPinName);

protected:
	/* Called instead of ExecuteInput while the game is fast forwarded along a route to the node chosen by user. */
	virtual void FastForwardInput(const FName& PinName, const FName& OutputPinName);

	/* True until the node triggers the output expected from the fast forwarded input. */
	bool IsFastForwardOutputPending(const FName& OutputPinName) const { return PendingFastForwardOutputPinName == OutputPinName; }

public:
	/* Returns false if the signal received by InputPinName can't leave the node by OutputPinName.
	 * InputPinName is None for the active node starting the route. */
	virtual bool CanFastForward(const FName& InputPinName, const FName& OutputPinName) const { return true; }

private:
	/* Output expected from the fast forwarded input, until the node triggers it. */
	FName PendingFastForwardOutputPinName = NAME_None;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_ActivationState)
	EFlowNodeState ActivationState = EFlowNodeState::NeverActivated;

public:
	void SetActivationState(const EFlowNodeState NewActivationState);

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	EFlowNodeState GetActivationState() const { return ActivationState; }

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	bool HasFinished() const { return EFlowNodeState_Classifiers::IsFinishedState(ActivationState); }

protected:
	/* Called on clients after ActivationState replicated from the server changed. */
	UFUNCTION(BlueprintNativeEvent, Category = "FlowNode")
	void OnRep_ActivationState(const EFlowNodeState PreviousActivationState);
	virtual void OnRep_ActivationState_Implementation(const EFlowNodeState PreviousActivationState) {}

protected:
	/* Trigger execution of input pin. */
	void TriggerInput(const FName& PinName, const EFlowPinActivationType ActivationType = EFlowPinActivationType::Default);

protected:
	void Deactivate();

public:
	virtual void TriggerFirstOutput(const bool bFinish) override;
	virtual void TriggerOutput(FName PinName, const bool bFinish = false, const EFlowPinActivationType ActivationType = EFlowPinActivationType::Default) override;
	virtual void Finish() override;

private:
	void ResetRecords();

//////////////////////////////////////////////////////////////////////////
// Preload Content (subclasses must implement IFlowPreloadableInterface to use this code)

public:
	/* Called by FFlowPreloadHelper at policy-determined lifecycle points, and directly by callers for ManualOnly timing. */
	void TriggerPreload();
	void TriggerFlush();

	/* Returns true if this node's content is currently preloaded. */
	bool IsContentPreloaded() const;

	/* Called when async preloading finishes (i.e. PreloadContent returned PreloadInProgress). Updates helper state and fires "Preloaded" output.
	 * Async C++ nodes call this from their completion delegate; async Blueprint nodes call it on self.
	 * Safe to call from within PreloadContent() (e.g. if FStreamableManager fires synchronously).
	 * Must be called on the game thread. No-op if called after TriggerFlush (cancellation guard). */
	UFUNCTION(BlueprintCallable, Category = "Preload Content")
	void NotifyPreloadComplete();

protected:
	/* Instanced preload helper allocated at InitializeInstance for nodes implementing IFlowPreloadableInterface.
	 * Remains uninitialized (invalid) for non-preloadable nodes. */
	UPROPERTY(Transient)
	TInstancedStruct<FFlowPreloadHelper> PreloadHelper;

	bool TryInitializePreloadHelper();
	void DeinitializePreloadHelper();

	/* Forwards PinName to the PreloadHelper if one exists. Returns true if the helper consumed the pin. */
	bool DispatchExecuteInputToPreloadHelper(const FName& PinName);

//////////////////////////////////////////////////////////////////////////
// SaveGame support

public:
	virtual bool ShouldSave_Implementation() override;
	
	UFUNCTION(BlueprintCallable, Category = "FlowNode")
	void SaveInstance(FFlowNodeSaveData& NodeRecord);

	UFUNCTION(BlueprintCallable, Category = "FlowNode")
	void LoadInstance(const FFlowNodeSaveData& NodeRecord);

protected:
	UFUNCTION(BlueprintNativeEvent, Category = "FlowNode")
	void OnLoad();

	UFUNCTION(BlueprintNativeEvent, Category = "FlowNode")
	void OnPassThrough();

//////////////////////////////////////////////////////////////////////////
// Utils

public:
#if WITH_EDITOR
	UFlowNode* GetInspectedInstance() const;

	TMap<uint8, FPinRecord> GetWireRecords() const;
#endif

#if !UE_BUILD_SHIPPING
	TArray<FPinRecord> GetPinRecords(const FName& PinName, const EEdGraphPinDirection PinDirection, int32& OutTotalPinRecords) const;
#endif

	/* Information displayed while node is working - displayed over node as NodeInfoPopup. */
	FString GetStatusStringForNodeAndAddOns() const;

#if WITH_EDITOR
	virtual bool GetStatusBackgroundColor(FLinearColor& OutColor) const;
#endif

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Get Status Background Color"))
	bool K2_GetStatusBackgroundColor(FLinearColor& OutColor) const;

#if WITH_EDITOR

public:
	virtual FString GetAssetPath();
	virtual UObject* GetAssetToEdit();
	virtual AActor* GetActorToFocus();
#endif

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Get Asset Path"))
	FString K2_GetAssetPath();

	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Get Asset To Edit"))
	UObject* K2_GetAssetToEdit();

	UFUNCTION(BlueprintImplementableEvent, Category = "FlowNode", meta = (DisplayName = "Get Actor To Focus"))
	AActor* K2_GetActorToFocus();

public:
	UFUNCTION(BlueprintPure, Category = "FlowNode")
	static FString GetIdentityTagDescription(const FGameplayTag& Tag);

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	static FString GetIdentityTagsDescription(const FGameplayTagContainer& Tags);

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	static FString GetNotifyTagsDescription(const FGameplayTagContainer& Tags);

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	static FString GetClassDescription(const TSubclassOf<UObject> Class);

	UFUNCTION(BlueprintPure, Category = "FlowNode")
	static FString GetProgressAsString(float Value);
};
