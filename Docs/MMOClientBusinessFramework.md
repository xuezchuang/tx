# MMO Client Business Framework

This layer is the application spine for future MMO business features. It does
not define server rules. It coordinates session lifetime, feature lifetime,
commands, asynchronous operations, inbound events and reactive UI state.

## Runtime flow

```text
Input / Widget
    -> typed service or UMMOClientIntentSubsystem (validation)
    -> UMMOClientCommandSubsystem (one registered handler is required)
    -> online adapter or standalone adapter
    -> UMMOClientEventRouterSubsystem
    -> feature reducer / canonical state subsystem
    -> UMMOClientViewModel
    -> Widget
```

`UMMOClientBusinessSubsystem` owns the surrounding context:

- business session phase and `SessionEpoch`;
- old/new session-context notifications, including identity or server changes
  that do not change phase;
- feature registration, dependencies, readiness and scoped reset;
- asynchronous operation state, timeouts, cancellation and recent history;
- account/character/world lifetime boundaries.

Network connectivity is deliberately not treated as proof that a character is
in the world. Online flow is:

```text
Offline -> Connecting -> Authenticating -> CharacterSelect
        -> LoadingWorld -> InWorld -> LeavingWorld
```

A disconnect enters `Reconnecting`, increments `SessionEpoch`, fails active
operations and resets Account/Character/World projections. Reducers reject an
event from an older epoch before it can mutate state. Because the runtime uses
one global epoch, every epoch change terminates every active operation; no
operation is allowed to survive into a context in which its result would be
rejected.

`OnSessionPhaseChanged` is for phase transitions;
`OnSessionContextChanged` is the complete reactive context stream. ViewModels
subscribe to both, so replacing an account in `CharacterSelect` or updating a
`ServerId` in `Authenticating` cannot become an invisible same-phase change.

Command admission is also gated by feature scope:

| Scope | Required context |
| --- | --- |
| Application | any phase except `ShuttingDown` |
| Account | authenticated account in `CharacterSelect`, `LoadingWorld` or `InWorld` |
| Character | account and character in `LoadingWorld` or `InWorld` |
| World | account, character, entity and world in `InWorld` |

Every accepted command receives one `OperationId`. The command subsystem
injects that value into payloads exposing `ClientOperationId`, so adapters,
observers and the operation registry use the same correlation id. Intent entry
points also derive a stable payload correlation key and reject an identical
in-flight mutation until its first operation reaches a terminal state.
Public operation transitions are rejected during session reset or feature
registry callbacks, and when the operation epoch no longer matches the runtime.
The runtime uses a private failure path only to close operations atomically
during reset, timeout or feature removal.

Session and feature lifecycle delegates are observation windows. A listener
that needs to start another session transition or operation should schedule it
for the next game-thread Tick; synchronous nested mutation is rejected so all
observers see the same old/new snapshot pair.

A public scoped reset always commits a legal session boundary. A World or
Character reset with an authenticated account returns to `CharacterSelect`,
where `BeginWorldEntry` can safely start a new load; it never exposes an
`InWorld` context whose entity or world identity has already been cleared.

## Adding a feature

1. Add a stable feature id and command/event names. Do not put ad-hoc strings in
   widgets or transport code.
2. Derive an optional `UMMOClientFeature` and configure its scope and
   dependencies. Register command handlers and reducers in activation; unregister
   them in deactivation.
3. Put authoritative client projections in a state subsystem. Validate a full
   update before committing it, and provide an idempotent reset callback.
4. Keep the typed UI-facing method in a service/intent subsystem. It performs
   only client preflight, then calls `SubmitCommand`.
5. Implement both adapters against the same command:
   - online adapter: serialize/send and return `AwaitingServer`;
   - standalone adapter: execute local simulation, route the resulting event and
     return `Completed`.
6. Decode a server message into a typed `FInstancedStruct` and send it through
   `UMMOClientEventRouterSubsystem`. The reducer returns `Applied`, `Duplicate`,
   `Stale`, `Invalid` or `NeedsResync`.
7. Derive a page/HUD object from `UMMOClientViewModel`. Subscribe to stores in
   `OnActivated`, unsubscribe in `OnDeactivated`, and expose presentation-ready
   values to UMG. Override `OnSessionContextChanged` when identity/server
   changes matter even if the phase stays the same.

## Command handler example

```cpp
Commands->RegisterCommandHandler(
    FMMOClientFeatureIds::World,
    FMMOClientCommandNames::InteractNpc,
    FMMOClientNpcInteractionIntent::StaticStruct(),
    this,
    FMMOClientCommandHandler::CreateUObject(
        this, &UMyWorldAdapter::HandleInteractNpc),
    Error);

EMMOClientCommandDispatchResult UMyWorldAdapter::HandleInteractNpc(
    const FMMOClientCommandEnvelope& Envelope,
    FMMOClientError& OutError)
{
    const FMMOClientNpcInteractionIntent* Intent =
        Envelope.Payload.GetPtr<FMMOClientNpcInteractionIntent>();
    if (!Intent)
    {
        OutError.Category = EMMOClientErrorCategory::Validation;
        OutError.ReasonKey = TEXT("npc_intent_invalid");
        return EMMOClientCommandDispatchResult::Rejected;
    }

    // Serialize and send using Envelope.OperationId as request correlation.
    return EMMOClientCommandDispatchResult::AwaitingServer;
}
```

When the response is applied, the adapter calls `CompleteCommand` with the
authoritative revision. Server rejection calls `FailCommand` with a stable
`ReasonKey`. If neither happens before the configured deadline, the business
runtime changes the operation to `TimedOut` automatically.

A reducer normally runs only while its owning feature is `Ready`. A reducer
whose sole job is to apply a full resync snapshot may opt into
`bAllowWhenDegraded`; ordinary incremental events remain blocked until that
snapshot restores the feature.

## Configured feature assets

Native feature classes need no asset packaging setup. A Blueprint feature put
in `FeatureClasses` is a soft reference: give its asset a Primary Asset Label
with the appropriate cook rule, or include its directory in the project's cook
settings. A missing cooked class is logged and skipped instead of leaving a
partially registered feature.

## Framework invariants

- A command without a registered handler fails with `command_handler_missing`;
  it never reports false success.
- UI treats a returned operation id as accepted for dispatch, not as server
  success.
- New online business adapters mutate canonical state only through reducers.
- UI consumes ViewModels and operation state, not transport callbacks.
- Transport publishes connectivity; it does not know which business stores to
  clear.
- Feature reset callbacks are safe to call repeatedly.
- Async results and inbound events must match the current `SessionEpoch`.
- Online and standalone modes share commands, reducers, stores and ViewModels;
  only their adapters differ.

The existing bootstrap and equipment response handlers are retained as a
compatibility path for the current transport. They are the explicit migration
boundary: future protocol messages should use command/event envelopes, and
those two handlers can move behind reducers when their final wire schema is
defined.
