---
title: Data Pins
layout: default
---

Data Pins pass typed values (single values or arrays) between Flow Nodes and across graph boundaries. The system is built on Unreal's Struct Utils (`FInstancedStruct`) and does not depend on the Blueprint VM.

## Pull-based resolution

Unlike exec pins, Data Pins do not push values along wires. Values are resolved on demand when a node reads an input pin:
* If the input pin is connected, Flow queries the connected supplier via `IFlowDataPinValueSupplierInterface::TrySupplyDataPin`.
* If unconnected, the node falls back to its own default property value.

Both Flow Nodes and [AddOns](AddOns.html) can declare Data Pins. AddOn Data Pins appear directly on the owning node. `Reroute` nodes support Data Pins and retype themselves when connected to a different type. During PIE, hovering a Data Pin displays its resolved value in the tooltip.

## Supported types and conversions

Standard pin types (`FFlowPinTypeNamesStandard`):
* Primitives and enums: `Bool`, `Int`, `Int64`, `Float`, `Double`, `Enum`
* Strings: `Name`, `String`, `Text`
* Math: `Vector`, `Rotator`, `Transform`
* Tags and Unreal types: `GameplayTag`, `GameplayTagContainer`, `InstancedStruct`, `Object`, `Class`

Each type supports single values and arrays (`EPinContainerType::None` or `Array`).

Compatible types convert automatically when wired, including numeric conversions, string-like conversions, `GameplayTag` <-> `GameplayTagContainer`, and any standard type to `String`. Type matching rules are defined by `FFlowPinConnectionPolicy` and can be customized per `UFlowAsset` subclass by overriding `InitializePinConnectionPolicy`.

## Exposing and reading Data Pins

### Declaring pins on nodes
* **Native C++ properties** - mark a `UPROPERTY` with `meta = (DefaultForInputFlowPin, FlowPinType = "...")` for an input pin with a default value, or `meta = (SourceForOutputFlowPin, FlowPinType = "...")` for an output pin bound to that property.
* **Wrapper structs** - use `FFlowDataPinValue_*` structs (e.g. `FFlowDataPinValue_Int`, `FFlowDataPinValue_Object`) for C++ or Blueprint properties, or `TArray<FFlowNamedDataPinProperty>` for per-instance dynamic pins (as in `Define Properties`).

### Reading values
* **C++** - call `TryResolveDataPinValue<TFlowPinType>` or `TryResolveDataPinValues<TFlowPinType>` on `UFlowNodeBase` (dedicated overloads exist for enums).
* **Blueprint** - use the `Resolve As ...` and `Resolve As ... Array` functions from `UFlowDataPinBlueprintLibrary`.

Minimal C++ node reading a bound input Data Pin and exposing a bound output Data Pin:

```cpp
UCLASS(meta = (DisplayName = "Multiply"))
class UFlowNode_Multiply : public UFlowNode
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Math", meta = (DefaultForInputFlowPin, FlowPinType = "Float"))
    float Multiplier = 2.0f;

    UPROPERTY(VisibleAnywhere, Category = "Math", meta = (SourceForOutputFlowPin, FlowPinType = "Float"))
    float Result = 0.0f;

    virtual void ExecuteInput(const FName& PinName) override
    {
        float ResolvedMultiplier = Multiplier;
        TryResolveDataPinValue<FFlowPinType_Float>(GET_MEMBER_NAME_CHECKED(ThisClass, Multiplier), ResolvedMultiplier);

        Result = ResolvedMultiplier * 10.0f;
        TriggerFirstOutput(true);
    }
};
```

### Supplying values dynamically
The default `UFlowNode::TrySupplyDataPin` reads bound output properties automatically. To compute output values on demand:
* **C++** - add a typed pin to `OutputPins` and override `IFlowDataPinValueSupplierInterface::TrySupplyDataPin`.
* **Blueprint** - inherit from `UFlowNode_BlueprintDataPinSupplierBase` and override `BP_TrySupplyDataPin`.

```cpp
// In constructor
OutputPins.Add(FFlowPin(TEXT("Computed"), FFlowPinType_Float::GetPinTypeNameStatic()));

// Override IFlowDataPinValueSupplierInterface
FFlowDataPinResult UMyFlowNode::TrySupplyDataPin(const FName PinName) const
{
    if (PinName == TEXT("Computed"))
    {
        return FFlowDataPinResult(FFlowDataPinValue_Float(ComputeValue()));
    }

    return Super::TrySupplyDataPin(PinName);
}
```

## Passing data across graphs

* **Graph inputs** - define properties on the asset's `Start` node (`UFlowNode_Start`). They appear as input Data Pins on any `SubGraph` node running that asset.
* **Flow Asset Params** (`UFlowAssetParams`, experimental) - a DataAsset synchronized with a Flow Asset's `Start` node properties, with inheritance via `ParentParams`. It can be assigned statically or via input pin on a `SubGraph` node, or passed to `UFlowAsset::StartFlow`. On a `SubGraph` node, resolution order is: connected input pin -> assigned `AssetParams` -> `Start` node default.
* **Graph outputs** - declare outputs in `UFlowAsset::OutputDataPinDeclarations`. Write them during execution with `Set Graph Output` (`UFlowNode_SetGraphOutput`) or `Finish` (`UFlowNode_Finish`). When the SubGraph finishes, the output snapshot is forwarded to the owning `SubGraph` node and exposed on its output Data Pins.

## Built-in Data Pin nodes

* `Define Properties` - exposes literal values as output Data Pins.
* `Format Text` and `Log` - format `FText` using connected input Data Pins (`{PinName}`).
* `Start`, `Set Graph Output`, `Finish`, `SubGraph` - graph boundary inputs and outputs.
* `Compare Values` and `Require Gameplay Tags` - predicate AddOns reading Data Pins.

## Custom pin types

External plugins can register custom `FFlowPinType` and `FFlowDataPinValue` structs via `UFlowPinSubsystem::RegisterPinType` and extend `FFlowPinConnectionPolicy` to define how they connect and convert.
