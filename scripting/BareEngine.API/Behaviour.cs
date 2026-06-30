namespace BareEngine.API;

public abstract class Behaviour
{
    public uint EntityId { get; internal set; }

    protected virtual void Awake() { }

    protected virtual void Update(float deltaTime) { }

    internal void InvokeAwake() => Awake();

    internal void InvokeUpdate(float dt) => Update(dt);
}