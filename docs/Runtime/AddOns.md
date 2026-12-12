---
title: AddOns
layout: default
---

AddOns let you compose modular behavior onto Flow Nodes instead of building large, monolithic node classes. An AddOn is a `UFlowNodeAddOn` sub-object attached to a Flow Node or to another AddOn. Both `UFlowNode` and `UFlowNodeAddOn` inherit from `UFlowNodeBase`, so they share lifecycle, pin, validation and debug APIs.

## Working with AddOns in the editor

* Right-click a node or AddOn and choose **AddOns -> Attach AddOn...**, or use the **Attach AddOn...** dropdown in the Details panel.
* AddOns can be nested inside other AddOns (e.g. predicates inside `AND`, `OR`, `NOT` or `Case`).
* In Editor Preferences (**Flow Graph -> User Settings**):
  * `bShowAddOnsInNodeDetails` displays the editable AddOn hierarchy inside the owning node's Details panel.
  * `bShowAddonDescriptions` appends attached AddOn descriptions to the owning node's description.

## Extending a Flow Node

From a node's perspective, an attached AddOn can add pins to it and drive its execution:
* **Pins** - AddOns can add exec pins (`InputPins`, `OutputPins`, `GetContextInputs`, `GetContextOutputs`) and [Data Pins](DataPins.html) to their owning node. If an AddOn defines `InputPins`, its `ExecuteInput` runs only for those pins. Otherwise it runs for every input received by the owning node.
* **Control** - AddOns can trigger outputs or finish the owning node via `TriggerOutput`, `TriggerFirstOutput` and `Finish`, and access it through `GetFlowNode` or `FindOwningFlowNode`.

Minimal C++ AddOn that adds a `Skip` input and `Skipped` output to its owning node:

```cpp
UCLASS(meta = (DisplayName = "Skip"))
class UFlowNodeAddOn_Skip : public UFlowNodeAddOn
{
    GENERATED_BODY()

public:
    UFlowNodeAddOn_Skip()
    {
        InputPins.Add(FFlowPin(TEXT("Skip")));
#if WITH_EDITORONLY_DATA
        OutputPins.Add(FFlowPin(TEXT("Skipped")));
#endif
    }

    virtual void ExecuteInput(const FName& PinName) override
    {
        TriggerOutput(TEXT("Skipped"), true);
    }

    virtual EFlowAddOnAcceptResult AcceptFlowNodeAddOnParent_Implementation(
        const UFlowNodeBase* ParentTemplate,
        const TArray<UFlowNodeAddOn*>& AdditionalAddOnsToAssumeAreChildren) const override
    {
        return EFlowAddOnAcceptResult::TentativeAccept;
    }
};
```

## Lifecycle and state

* **Lifecycle** - AddOns are instanced alongside their owning Flow Node and receive `InitializeInstance`, `OnActivate`, `ExecuteInput`, `ForceFinishNode`, `Cleanup` and `DeinitializeInstance`.
* **SaveGame** - Properties marked `SaveGame` serialize automatically (`ShouldSave`, `OnSave`). `OnLoad` is not called on AddOns, so restore logic belongs on the owning node.
* **Replication** - Properties marked `Replicated` are pushed to clients via `MarkReplicatedPropertiesDirty`.
* **Validation** - AddOns participate in asset validation via `ValidateNode` and `K2_ValidateNode`.
* **Blueprints** - AddOns can be implemented in Blueprints as `UFlowNodeAddOnBlueprint` subclasses of `UFlowNodeAddOn`.

## Built-in AddOns

| AddOn | Interface | Role |
|---|---|---|
| `AND`, `OR`, `NOT` | `IFlowPredicateInterface` | Combine nested predicates on `Branch` or `Switch` cases. |
| `Compare Values` | `IFlowPredicateInterface` | Compares two Data Pin values using the asset's pin type rules. |
| `Require Gameplay Tags` | `IFlowPredicateInterface` | Checks a Gameplay Tag or Tag Container Data Pin against tag requirements. |
| `Case` | `IFlowSwitchCaseInterface` | Adds a named output pin to `Switch` and evaluates its child predicates. |

Nodes can also define custom AddOn interfaces for node-specific hooks, such as `IFlowPlayLevelSequenceAddOnInterface` for configuring spawned sequence actors before playback.

## Attachment rules

Attachment is opt-in on both sides:
* A parent node or AddOn overrides `AcceptFlowNodeAddOnChild` to allow or reject specific AddOn classes or interfaces.
* An AddOn overrides `AcceptFlowNodeAddOnParent` to opt into specific parent types.

Both results combine through `EFlowAddOnAcceptResult` with priority `Undetermined` < `TentativeAccept` < `Reject`. At least one side must return `TentativeAccept`, and `Reject` always wins.

Parent nodes query their attached AddOns with `ForEachAddOn` and `ForEachAddOnForClass` (recursively or immediate children only):

```cpp
EFlowAddOnAcceptResult UMyFlowNode::AcceptFlowNodeAddOnChild_Implementation(
    const UFlowNodeAddOn* AddOnTemplate,
    const TArray<UFlowNodeAddOn*>& AdditionalAddOnsToAssumeAreChildren) const
{
    if (IFlowPredicateInterface::ImplementsInterfaceSafe(AddOnTemplate))
    {
        return EFlowAddOnAcceptResult::TentativeAccept;
    }

    return Super::AcceptFlowNodeAddOnChild_Implementation(AddOnTemplate, AdditionalAddOnsToAssumeAreChildren);
}

void UMyFlowNode::ExecuteInput(const FName& PinName)
{
    ForEachAddOnForClassConst<UFlowPredicateInterface>([](const UFlowNodeAddOn& AddOn)
    {
        const bool bPassed = IFlowPredicateInterface::Execute_EvaluatePredicate(&AddOn);
        return bPassed ? EFlowForEachAddOnFunctionReturnValue::Continue : EFlowForEachAddOnFunctionReturnValue::BreakWithFailure;
    });
}
```
