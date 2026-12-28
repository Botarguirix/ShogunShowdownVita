// Lista de operaciones de la maquina. d: destino; a, b: casillas que lee; m: numero, direccion o destino de salto.
#pragma once
#include <cstdint>
struct Clase;
#define VM_ENT(X, T) X(ADD##T) X(SUB##T) X(MUL##T) X(AND##T) X(OR##T) X(XOR##T) X(SHL##T) X(SHR##T) X(SHRU##T) X(DIV##T) X(DIVU##T) X(REM##T) X(REMU##T) X(NEG##T) X(NOT##T) X(ADDI##T)
#define VM_DEC(X, T) X(ADD##T) X(SUB##T) X(MUL##T) X(DIV##T) X(REM##T) X(NEG##T)
#define VM_CMP(X, T) X(EQ##T) X(NE##T) X(LT##T) X(LE##T) X(LTU##T) X(LEU##T) X(BEQ##T) X(BNE##T) X(BLT##T) X(BLE##T) X(BLTU##T) X(BLEU##T)
#define VM_ACC(X, P) X(P##U8) X(P##I8) X(P##U16) X(P##I16) X(P##32) X(P##64) X(P##S)
#define VM_OPS(X) \
    X(NADA) X(MOV32) X(MOV64) X(MOVV) X(K32) X(K64) X(LEA) X(ZERO) VM_ENT(X, 4) VM_ENT(X, 8) X(MULI) X(ANDI) X(SHLI) X(SHRI) VM_DEC(X, F) VM_DEC(X, D) \
    VM_CMP(X, 4) VM_CMP(X, 8) VM_CMP(X, F) VM_CMP(X, D) X(BEQI) X(BNEI) X(BLTI) X(BLEI) X(BGTI) X(BGEI) X(BLTUI) X(BLEUI) X(BGTUI) X(BGEUI) X(BT4) X(BF4) X(BT8) X(BF8) X(BR) X(SWITCH) \
    X(C4I1) X(C4U1) X(C4I2) X(C4U2) X(C4I8) X(C4U8) X(C4F) X(C4D) X(C4UD) X(C84) X(C8F) X(C8D) X(C8UD) X(CFD) X(CDF) X(CF4) X(CFU4) X(CF8) X(CFU8) X(CD4) X(CDU4) X(CD8) X(CDU8) X(OVFA) X(OVFC) \
    VM_ACC(X, LD) VM_ACC(X, ST) VM_ACC(X, EL) VM_ACC(X, SE) VM_ACC(X, LG) VM_ACC(X, SG) X(LEAE) X(FL32) X(FS32) X(FLS) X(FSS) X(COPIA) X(CERO) \
    X(INICLASE) X(NONULO) X(CALL) X(CALLV) X(CALLIT) X(NUEVO) X(NUEVOARR) X(NUEVOMD) X(IDXMD) X(DELEG0) X(DELEG1) X(CAJA) X(CAJAF) X(CAJAN) X(CAJANF) X(SACA) X(SACAN) X(CAST) X(ESDE) X(LARGO) X(FTNV) X(FTNI) \
    X(LANZA) X(RELANZA) X(TRY) X(SAL) X(FINF) X(RET) X(RET32) X(RET64) X(RETV) X(LOCALLOC) X(CPBLK) X(INITBLK)
namespace vm {
#define X(n) O_##n,
enum Operacion : uint16_t { VM_OPS(X) O_N };
#undef X
struct Nul { Clase *k; uint32_t hv, v, tv, tam; };  // valor que puede faltar: donde estan sus dos campos
enum : uint32_t { FIN = 0xffffffffu, FIN_F = 0xfffffffeu };
}
