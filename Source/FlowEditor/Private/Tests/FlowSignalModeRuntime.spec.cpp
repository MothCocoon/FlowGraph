// Copyright https://github.com/MothCocoon/FlowGraph/graphs/contributors

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FlowAsset.h"
#include "FlowSubsystem.h"
#include "GameFramework/Actor.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "FlowSignalModeRuntimeTestTypes.h"

BEGIN_DEFINE_SPEC(FFlowSignalModeRuntimeSpec, "FlowEditor.SignalModeRuntime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UGameInstance> GameInstance;
	TStrongObjectPtr<UFlowSubsystem> Subsystem;
	TStrongObjectPtr<UFlowAsset> RootTemplate;
	TStrongObjectPtr<UFlowAsset> RootInstance;
	UWorld* World = nullptr;
	AActor* OwnerActor = nullptr;

	template <class T>
	T* AddNode(UFlowAsset& Template) const
	{
		T* Node = NewObject<T>(&Template);
		Node->SetGuid(FGuid::NewGuid());

		const FMapProperty* NodesProperty = FindFProperty<FMapProperty>(UFlowAsset::StaticClass(), TEXT("Nodes"));
		NodesProperty->ContainerPtrToValuePtr<TMap<FGuid, TObjectPtr<UFlowNode>>>(&Template)->Add(Node->GetGuid(), Node);
		return Node;
	}

	void Connect(UFlowNode& From, UFlowNode& To) const
	{
		const FMapProperty* ConnectionsProperty = FindFProperty<FMapProperty>(UFlowNode::StaticClass(), TEXT("Connections"));
		ConnectionsProperty->ContainerPtrToValuePtr<TMap<FName, FConnectedPin>>(&From)
			->Add(UFlowNode::DefaultOutputPin.PinName, FConnectedPin(To.GetGuid(), UFlowNode::DefaultInputPin.PinName));
	}

	void CreateRootInstance()
	{
		RootInstance.Reset(Subsystem->CreateRootFlow(OwnerActor, RootTemplate.Get()));
	}

	template <class T>
	T* GetInstanceNode(const UFlowNode& TemplateNode) const
	{
		return RootInstance ? Cast<T>(RootInstance->GetNode(TemplateNode.GetGuid())) : nullptr;
	}
END_DEFINE_SPEC(FFlowSignalModeRuntimeSpec)

void FFlowSignalModeRuntimeSpec::Define()
{
	const FName In = UFlowNode::DefaultInputPin.PinName;

	BeforeEach([this]()
	{
		GameInstance.Reset(NewObject<UGameInstance>(GEngine));
		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->SetGameInstance(GameInstance.Get());
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.OwningGameInstance = GameInstance.Get();
		Context.SetCurrentWorld(World);

		Subsystem.Reset(NewObject<UFlowSubsystem>(GameInstance.Get()));
		RootTemplate.Reset(NewObject<UFlowAsset>());
		OwnerActor = World->SpawnActor<AActor>();
	});

	AfterEach([this]()
	{
		Subsystem->AbortActiveFlows();
		if (RootInstance.IsValid())
		{
			RootInstance->FinishFlowInstance(EFlowFinishPolicy::Keep);
			RootInstance->DeinitializeInstance();
		}
		RootInstance.Reset();

		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);

		OwnerActor = nullptr;
		World = nullptr;
		GameInstance.Reset();
		Subsystem.Reset();
		RootTemplate.Reset();
	});

	It("blocks a node that is not active", [this, In]()
	{
		UFlowSignalModeTestNode* A = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* B = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* C = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		Connect(*A, *B);
		Connect(*B, *C);

		CreateRootInstance();
		UFlowSignalModeTestNode* BInstance = GetInstanceNode<UFlowSignalModeTestNode>(*B);
		UFlowSignalModeTestNode* CInstance = GetInstanceNode<UFlowSignalModeTestNode>(*C);
		TestNotNull("Downstream nodes exist", CInstance);

		TestTrue("SetSignalMode accepts Disabled", BInstance->SetSignalMode(EFlowSignalMode::Disabled));

		RootInstance->TriggerInput(A->GetGuid(), In, FConnectedPin());

		TestEqual("Disabled node does not execute", BInstance->ExecuteInputCount, 0);
		TestEqual("Disabled node blocks downstream", CInstance->ExecuteInputCount, 0);
	});

	It("allows execution after re-enabling", [this, In]()
	{
		UFlowSignalModeTestNode* A = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* B = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* C = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		Connect(*A, *B);
		Connect(*B, *C);

		CreateRootInstance();
		UFlowSignalModeTestNode* BInstance = GetInstanceNode<UFlowSignalModeTestNode>(*B);
		UFlowSignalModeTestNode* CInstance = GetInstanceNode<UFlowSignalModeTestNode>(*C);

		TestTrue("SetSignalMode accepts Disabled", BInstance->SetSignalMode(EFlowSignalMode::Disabled));
		RootInstance->TriggerInput(A->GetGuid(), In, FConnectedPin());
		TestEqual("Disabled node does not execute", BInstance->ExecuteInputCount, 0);

		TestTrue("SetSignalMode accepts Enabled", BInstance->SetSignalMode(EFlowSignalMode::Enabled));
		RootInstance->TriggerInput(A->GetGuid(), In, FConnectedPin());

		TestEqual("Node executes after re-enabling", BInstance->ExecuteInputCount, 1);
		TestEqual("Downstream executes after re-enabling", CInstance->ExecuteInputCount, 1);
	});

	It("bypasses a node with PassThrough", [this, In]()
	{
		UFlowSignalModeTestNode* A = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* B = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowSignalModeTestNode* C = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		Connect(*A, *B);
		Connect(*B, *C);

		CreateRootInstance();
		UFlowSignalModeTestNode* BInstance = GetInstanceNode<UFlowSignalModeTestNode>(*B);
		UFlowSignalModeTestNode* CInstance = GetInstanceNode<UFlowSignalModeTestNode>(*C);

		TestTrue("SetSignalMode accepts PassThrough", BInstance->SetSignalMode(EFlowSignalMode::PassThrough));

		RootInstance->TriggerInput(A->GetGuid(), In, FConnectedPin());

		TestEqual("PassThrough node does not execute its logic", BInstance->ExecuteInputCount, 0);
		TestEqual("PassThrough node triggers downstream", CInstance->ExecuteInputCount, 1);
	});

	It("cleans up an active node switched to PassThrough", [this]()
	{
		UFlowSignalModeTestNode* B = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());

		CreateRootInstance();
		UFlowSignalModeTestNode* BInstance = GetInstanceNode<UFlowSignalModeTestNode>(*B);

		BInstance->SetActivationState(EFlowNodeState::Active);
		TestTrue("SetSignalMode accepts PassThrough on an active node", BInstance->SetSignalMode(EFlowSignalMode::PassThrough));

		BInstance->Finish();

		TestEqual("Active PassThrough node completes", BInstance->GetActivationState(), EFlowNodeState::Completed);
		TestEqual("Active PassThrough node is cleaned up", BInstance->CleanupCount, 1);
	});

	It("rejects changes on the flow asset template", [this]()
	{
		UFlowSignalModeTestNode* B = AddNode<UFlowSignalModeTestNode>(*RootTemplate.Get());
		UFlowNode* TemplateB = RootTemplate->GetNode(B->GetGuid());
		TestNotNull("Template node exists", TemplateB);

		TestFalse("Template cannot be changed at runtime", TemplateB->SetSignalMode(EFlowSignalMode::Disabled));
		TestEqual("Template mode is unchanged", TemplateB->GetSignalMode(), EFlowSignalMode::Enabled);
	});

	It("respects AllowedSignalModes", [this]()
	{
		UFlowSignalModeRestrictedTestNode* B = AddNode<UFlowSignalModeRestrictedTestNode>(*RootTemplate.Get());

		CreateRootInstance();
		UFlowSignalModeRestrictedTestNode* BInstance = GetInstanceNode<UFlowSignalModeRestrictedTestNode>(*B);
		TestNotNull("Restricted node instance exists", BInstance);

		TestFalse("Disallowed mode is rejected", BInstance->SetSignalMode(EFlowSignalMode::Disabled));
		TestEqual("Disallowed mode leaves the node unchanged", BInstance->GetSignalMode(), EFlowSignalMode::Enabled);
	});
}

#endif