---
title: Signal Modes
layout: default
---

The Signal Modes concept was born from the need to support patching already released games. Flow Graphs serialize the state of their active nodes to a SaveGame. This works well, but there's one inherent limitation. If a player has a SaveGame with a given Flow Node active and serialized to a SaveGame, we cannot remove this node from the graph post-launch. Hence, we shouldn't remove any node post-launch to be perfectly safe.

## Basics

Yet we sometimes need to change the logic of our game in patches. Signal Modes provide a solution for that. It allows designers to mark nodes as:
* **Enabled** - Default state, node is fully executed.
* **Disabled** - No logic executed, any Input Pin activation is ignored. The node doesn't activate, so the signal stops there.
* **PassThrough** - Internal node logic not executed. All connected outputs are triggered, node finishes its work.

This way, we can deactivate nodes without removing them from the graph, so we can properly continue graph execution from a legacy SaveGame. Pin connections aren't serialized to a SaveGame, so we can safely change connections on pass-through nodes any way we need.

Signal Mode is set from the node's context menu, in the **Execution Override** section. It can't be changed during PIE.

## Runtime changes

A runtime flow instance can change its nodes' signal mode with `UFlowNode::SetSignalMode`. This is intended for cases where a game needs to disable or bypass a node while a flow is running, for example to close a path dynamically.

The call only works on a runtime flow instance (not the flow asset template) and only in a game world; it returns `false` and logs a warning otherwise. It also respects the node class's `AllowedSignalModes`.

Changing the mode affects future input activations. It does not interrupt a node that is already active: a node that is currently running, or waiting on a delegate, keeps running and can still trigger its outputs. To stop an active node, finish/abort the flow or handle it in the node's own logic. Setting a node to `Disabled` before it is activated is the reliable way to block a path.

`Disabled` ignores new input activations, so the signal stops at that node. `PassThrough` skips the node's logic and triggers its connected outputs, continuing the flow.

Runtime changes are not replicated. They also apply to the runtime flow instance only and are not written back to the flow asset template. Signal mode is part of the node's serialized state, so if the node is active when the game saves, the new mode can be stored in the save and applied when that save is loaded; a node that is not active typically is not saved and will use the flow asset's mode on the next run.

![image](../img/SignalModes-1.png)

By default, a note is logged every time a disabled node ignores its input or a pass-through node passes the signal. You can turn it off in Project Settings, in the Flow section, with `Log On Signal Disabled` and `Log On Signal Passthrough`.

## Allowed Signal Modes

The node author can limit the list of available signal modes for a given Flow Node class.
Some nodes are already acting like pass-through nodes by design, like Reroute or Sequence. It would be redundant or confusing to mark them as PassThrough, so we removed that from the list of available signal modes.

`AllowedSignalModes = {EFlowSignalMode::Enabled, EFlowSignalMode::Disabled};`
