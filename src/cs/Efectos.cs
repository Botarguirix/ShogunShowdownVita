// Zona de efectos de imagen: solo se conserva cuanto pesa; el efecto lo pinta el motor.
namespace UnityEngine.Rendering {
    public class VolumeProfile : ScriptableObject { public System.Collections.Generic.List<ScriptableObject> components; }
    public class Volume : MonoBehaviour {
        [SerializeField] bool m_IsGlobal = true;
        public float priority;
        public float blendDistance;
        public float weight = 1;
        public VolumeProfile sharedProfile;
    }
}
