// Lo poco que el motor necesita saber de los tipos de .NET y Unity, escrito a mano. Sustituye al tipos.h que genera el traductor.
#pragma once
#include "rt/rt.h"
#define CLASE_FIJA(n) extern Clase &K_##n;
CLASE_FIJA(System_String) CLASE_FIJA(System_Object) CLASE_FIJA(System_RuntimeType) CLASE_FIJA(System_Collections_IEnumerator) CLASE_FIJA(UnityEngine_Coroutine)
CLASE_FIJA(TMPro_TMP_Text) CLASE_FIJA(System_UInt16) CLASE_FIJA(System_Text_UTF8Encoding) CLASE_FIJA(System_Byte) CLASE_FIJA(object_arr)
struct O_System_Object : Obj {};
struct O_System_String : O_System_Object { int32_t f__stringLength; uint16_t f__firstChar; };
struct O_System_Array : O_System_Object { int32_t n, dims; };
struct O_System_Delegate : O_System_Object { void *f; Obj *obj, *lista; int32_t est; };
struct O_UnityEngine_Object : O_System_Object { iptr f_m_CachedPtr; };
struct V_System_RuntimeTypeHandle { iptr f_value; };
struct V_System_RuntimeFieldHandle { iptr f_value; };
struct V_System_Decimal { alignas(8) int32_t f_flags, f_hi, f_lo, f_mid; };
struct V_System_DateTime { uint64_t f__dateData; };
struct V_System_TimeSpan { int64_t f__ticks; };
struct V_Steamworks_AppId_t { uint32_t f_m_AppId; };
#define TRAMO(n) struct V_System_##n { iptr f__pointer; int32_t f__length; };
TRAMO(Span_1_char) TRAMO(ReadOnlySpan_1_char) TRAMO(Span_1_u1) TRAMO(ReadOnlySpan_1_u1)
#define HAY_System_RuntimeFieldHandle 1
#define HAY_System_Span_1_char 1
#define HAY_System_Span_1_u1 1
#define HAY_System_ReadOnlySpan_1_u1 1
struct V_UnityEngine_Color { float f_r, f_g, f_b, f_a; };
struct V_UnityEngine_AnimatorStateInfo { int32_t f_m_Name, f_m_Path, f_m_FullPath; float f_m_NormalizedTime, f_m_Length, f_m_Speed, f_m_SpeedMultiplier; int32_t f_m_Tag, f_m_Loop; };
struct V_UnityEngine_SceneManagement_Scene { int32_t f_m_Handle; };
struct V_UnityEngine_ParticleSystem_MinMaxGradient { int32_t f_m_Mode; Obj *f_m_GradientMin, *f_m_GradientMax; V_UnityEngine_Color f_m_ColorMin, f_m_ColorMax; };
// lo que el motor llama de la logica por su nombre (src/vm/datos.cpp)
void x_entrada(); void x_lienzos(); void x_medidas(Obj *o); void x_escena(V_UnityEngine_SceneManagement_Scene s, int32_t m); int32_t x_bot(int32_t a, int32_t b);
void x_entraEstado(Obj *o, Obj *a, V_UnityEngine_AnimatorStateInfo i, int32_t c); void x_saleEstado(Obj *o, Obj *a, V_UnityEngine_AnimatorStateInfo i, int32_t c);
