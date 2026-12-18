---
title: Flow 2.5 (work in progress)
---

This is the upcoming release. This page is updated regularly after changes are pushed to the repository.

This release includes pull requests from the community: 

## Flow Asset
* Flow Assets can now specify a `ReplicationCondition` (e.g. `COND_OwnerOnly`) to limit which clients receive an instance. SubGraphs left at `COND_None` inherit their parent's condition so clients without the parent don't receive orphan replicas.

## Flow Node
* Replicated properties on Flow Nodes and their AddOns now replicate object references natively through NetGUID and Iris instead of string paths, so runtime-spawned actors and replicated subobjects resolve on clients.

## Flow Node AddOns

## Misc
