// Operacion siempre terminada: en este port no hay cargas en segundo plano.
using System.Collections;
namespace UnityEngine.ResourceManagement.AsyncOperations {
    public struct AsyncOperationHandle<T> : IEnumerator { public T Result; public bool IsDone => true; public object Current => null; public bool MoveNext() => false; public void Reset() { } }
}
