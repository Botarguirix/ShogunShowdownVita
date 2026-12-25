// Luz 2D: guarda los mismos datos, en el mismo orden, que la original; la pinta el motor (src/dibujo).
namespace UnityEngine.Rendering.Universal {
    public class Light2D : MonoBehaviour {
        [SerializeField] int m_ComponentVersion;
        [SerializeField] int m_LightType = 3;
        [SerializeField] int m_BlendStyleIndex;
        [SerializeField] float m_FalloffIntensity = 0.5f;
        [SerializeField] Color m_Color = Color.white;
        [SerializeField] float m_Intensity = 1;
        [SerializeField] float m_LightVolumeIntensity = 1;
        [SerializeField] bool m_LightVolumeIntensityEnabled;
        [SerializeField] int[] m_ApplyToSortingLayers;
        [SerializeField] Sprite m_LightCookieSprite;
        [SerializeField] Sprite m_DeprecatedPointLightCookieSprite;
        [SerializeField] int m_LightOrder;
        [SerializeField] bool m_AlphaBlendOnOverlap;
        [SerializeField] int m_OverlapOperation;
        [SerializeField] float m_NormalMapDistance = 3;
        [SerializeField] int m_NormalMapQuality = 2;
        [SerializeField] bool m_UseNormalMap;
        [SerializeField] bool m_ShadowIntensityEnabled;
        [SerializeField] float m_ShadowIntensity = 0.75f;
        [SerializeField] bool m_ShadowVolumeIntensityEnabled;
        [SerializeField] float m_ShadowVolumeIntensity = 0.75f;
        [SerializeField] Bounds m_LocalBounds;
        [SerializeField] float m_PointLightInnerAngle = 360;
        [SerializeField] float m_PointLightOuterAngle = 360;
        [SerializeField] float m_PointLightInnerRadius;
        [SerializeField] float m_PointLightOuterRadius = 1;
        [SerializeField] int m_ShapeLightParametricSides = 5;
        [SerializeField] float m_ShapeLightParametricAngleOffset;
        [SerializeField] float m_ShapeLightParametricRadius = 1;
        [SerializeField] float m_ShapeLightFalloffSize = 0.5f;
        [SerializeField] Vector2 m_ShapeLightFalloffOffset;
        [SerializeField] Vector3[] m_ShapePath;
        public float intensity { get => m_Intensity; set => m_Intensity = value; }
        public Sprite lightCookieSprite { get => m_LightCookieSprite; set => m_LightCookieSprite = value; }
        public Color color { get => m_Color; set => m_Color = value; }
    }
}
