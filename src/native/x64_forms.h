// Made by tools/emitter/forms.ww from what Clang's assembler made of each form: do not edit.
// Each row: the form, its operation or condition, its registers, its memory (base, index, scale,
// displacement; base 255 for none), its immediate, and its bytes. 5540 forms.
#pragma once

#include <cstdint>

namespace ww::native::x64::forms {

enum class Form : uint8_t { Mov, Mov32, MovzxByte, Imul, Test, Test32, TestByte, Popcnt, Lzcnt, Tzcnt, Alu, Alu32, Cmov, Set, MovImm32, MovImmU32, MovImm64, Neg, Not, Inc, Dec, Idiv, Div, ImulWide, Div32, Bswap, CallReg, Push, Pop, TestImm, AluImm, ImulImm, ShiftCl, ShiftImm, Load, Load32, LoadByte, LoadSByte, LoadWord16, LoadSWord16, LoadSDword, Store, Store32, Store16, StoreByte, Lea, AluLoad, AluStore, StoreImm32, IncMem, StoreByteImm, CmpByteImm, TestByteMemImm, AluMemImm, Movsd, Movapd, Ucomisd, Cvtsd2ss, Cvtss2sd, Xorpd, Andpd, Unpcklpd, Unpckhpd, Punpcklqdq, Movhlps, Movlhps, Shufpd, Pxor, Cmpsd, Roundsd, Sd, Pd, Ps, Cvtps2pd, Unpcklps, Unpckhps, Packssdw, Packsswb, Punpcklbw, Punpcklwd, Punpckldq, Pcmpgtd, Pand, Pandn, Por, Cmpps, Cmppd, Shufps, Pshufd, Movmskps, Movmskpd, MovqToXmm, MovqFromXmm, Cvtsi2sd, Cvttsd2si, SdLoad, Loadsd, Storesd, MovlpdLoad, MovhpdLoad, MovhpdStore, Loadupd, Storeupd, Loadapd, UcomisdLoad, AndpdLoad, XorpdLoad, Three, ThreeLoad, Cqo, Ret, Ud2, Nop };
struct Row {
  Form form;
  uint8_t op, a, b, base, index, scale;
  int32_t disp;
  int64_t imm;
  uint8_t size;
  uint8_t bytes[15];
};
inline constexpr Row kRows[] = {
    {Form::Mov, 0, 0, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xc8}},  // mov rax, rcx
    {Form::Mov32, 0, 0, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xc8}},  // mov eax, ecx
    {Form::MovzxByte, 0, 0, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xc1}},  // movzx eax, cl
    {Form::Imul, 0, 0, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xc1}},  // imul rax, rcx
    {Form::Test, 0, 0, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xc8}},  // test rax, rcx
    {Form::Test32, 0, 0, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xc8}},  // test eax, ecx
    {Form::TestByte, 0, 0, 1, 255, 255, 1, 0, 0, 2, {0x84, 0xc8}},  // test al, cl
    {Form::Popcnt, 0, 0, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xc1}},  // popcnt rax, rcx
    {Form::Lzcnt, 0, 0, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xc1}},  // lzcnt rax, rcx
    {Form::Tzcnt, 0, 0, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xc1}},  // tzcnt rax, rcx
    {Form::Alu, 0, 0, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xc8}},  // add rax, rcx
    {Form::Alu32, 6, 0, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xc8}},  // xor eax, ecx
    {Form::Cmov, 12, 0, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xc1}},  // cmovl rax, rcx
    {Form::Mov, 0, 1, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xc9}},  // mov rcx, rcx
    {Form::Mov32, 0, 1, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xc9}},  // mov ecx, ecx
    {Form::MovzxByte, 0, 1, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xc9}},  // movzx ecx, cl
    {Form::Imul, 0, 1, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xc9}},  // imul rcx, rcx
    {Form::Test, 0, 1, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xc9}},  // test rcx, rcx
    {Form::Test32, 0, 1, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xc9}},  // test ecx, ecx
    {Form::TestByte, 0, 1, 1, 255, 255, 1, 0, 0, 2, {0x84, 0xc9}},  // test cl, cl
    {Form::Popcnt, 0, 1, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xc9}},  // popcnt rcx, rcx
    {Form::Lzcnt, 0, 1, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xc9}},  // lzcnt rcx, rcx
    {Form::Tzcnt, 0, 1, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xc9}},  // tzcnt rcx, rcx
    {Form::Alu, 0, 1, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xc9}},  // add rcx, rcx
    {Form::Alu32, 6, 1, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xc9}},  // xor ecx, ecx
    {Form::Cmov, 12, 1, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xc9}},  // cmovl rcx, rcx
    {Form::Mov, 0, 2, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xca}},  // mov rdx, rcx
    {Form::Mov32, 0, 2, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xca}},  // mov edx, ecx
    {Form::MovzxByte, 0, 2, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xd1}},  // movzx edx, cl
    {Form::Imul, 0, 2, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xd1}},  // imul rdx, rcx
    {Form::Test, 0, 2, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xca}},  // test rdx, rcx
    {Form::Test32, 0, 2, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xca}},  // test edx, ecx
    {Form::TestByte, 0, 2, 1, 255, 255, 1, 0, 0, 2, {0x84, 0xca}},  // test dl, cl
    {Form::Popcnt, 0, 2, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xd1}},  // popcnt rdx, rcx
    {Form::Lzcnt, 0, 2, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xd1}},  // lzcnt rdx, rcx
    {Form::Tzcnt, 0, 2, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xd1}},  // tzcnt rdx, rcx
    {Form::Alu, 0, 2, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xca}},  // add rdx, rcx
    {Form::Alu32, 6, 2, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xca}},  // xor edx, ecx
    {Form::Cmov, 12, 2, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xd1}},  // cmovl rdx, rcx
    {Form::Mov, 0, 3, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xcb}},  // mov rbx, rcx
    {Form::Mov32, 0, 3, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xcb}},  // mov ebx, ecx
    {Form::MovzxByte, 0, 3, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xd9}},  // movzx ebx, cl
    {Form::Imul, 0, 3, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xd9}},  // imul rbx, rcx
    {Form::Test, 0, 3, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xcb}},  // test rbx, rcx
    {Form::Test32, 0, 3, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xcb}},  // test ebx, ecx
    {Form::TestByte, 0, 3, 1, 255, 255, 1, 0, 0, 2, {0x84, 0xcb}},  // test bl, cl
    {Form::Popcnt, 0, 3, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xd9}},  // popcnt rbx, rcx
    {Form::Lzcnt, 0, 3, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xd9}},  // lzcnt rbx, rcx
    {Form::Tzcnt, 0, 3, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xd9}},  // tzcnt rbx, rcx
    {Form::Alu, 0, 3, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xcb}},  // add rbx, rcx
    {Form::Alu32, 6, 3, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xcb}},  // xor ebx, ecx
    {Form::Cmov, 12, 3, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xd9}},  // cmovl rbx, rcx
    {Form::Mov, 0, 4, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xcc}},  // mov rsp, rcx
    {Form::Mov32, 0, 4, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xcc}},  // mov esp, ecx
    {Form::MovzxByte, 0, 4, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xe1}},  // movzx esp, cl
    {Form::Imul, 0, 4, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xe1}},  // imul rsp, rcx
    {Form::Test, 0, 4, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xcc}},  // test rsp, rcx
    {Form::Test32, 0, 4, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xcc}},  // test esp, ecx
    {Form::TestByte, 0, 4, 1, 255, 255, 1, 0, 0, 3, {0x40, 0x84, 0xcc}},  // test spl, cl
    {Form::Popcnt, 0, 4, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xe1}},  // popcnt rsp, rcx
    {Form::Lzcnt, 0, 4, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xe1}},  // lzcnt rsp, rcx
    {Form::Tzcnt, 0, 4, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xe1}},  // tzcnt rsp, rcx
    {Form::Alu, 0, 4, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xcc}},  // add rsp, rcx
    {Form::Alu32, 6, 4, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xcc}},  // xor esp, ecx
    {Form::Cmov, 12, 4, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xe1}},  // cmovl rsp, rcx
    {Form::Mov, 0, 5, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xcd}},  // mov rbp, rcx
    {Form::Mov32, 0, 5, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xcd}},  // mov ebp, ecx
    {Form::MovzxByte, 0, 5, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xe9}},  // movzx ebp, cl
    {Form::Imul, 0, 5, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xe9}},  // imul rbp, rcx
    {Form::Test, 0, 5, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xcd}},  // test rbp, rcx
    {Form::Test32, 0, 5, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xcd}},  // test ebp, ecx
    {Form::TestByte, 0, 5, 1, 255, 255, 1, 0, 0, 3, {0x40, 0x84, 0xcd}},  // test bpl, cl
    {Form::Popcnt, 0, 5, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xe9}},  // popcnt rbp, rcx
    {Form::Lzcnt, 0, 5, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xe9}},  // lzcnt rbp, rcx
    {Form::Tzcnt, 0, 5, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xe9}},  // tzcnt rbp, rcx
    {Form::Alu, 0, 5, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xcd}},  // add rbp, rcx
    {Form::Alu32, 6, 5, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xcd}},  // xor ebp, ecx
    {Form::Cmov, 12, 5, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xe9}},  // cmovl rbp, rcx
    {Form::Mov, 0, 6, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xce}},  // mov rsi, rcx
    {Form::Mov32, 0, 6, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xce}},  // mov esi, ecx
    {Form::MovzxByte, 0, 6, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xf1}},  // movzx esi, cl
    {Form::Imul, 0, 6, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xf1}},  // imul rsi, rcx
    {Form::Test, 0, 6, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xce}},  // test rsi, rcx
    {Form::Test32, 0, 6, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xce}},  // test esi, ecx
    {Form::TestByte, 0, 6, 1, 255, 255, 1, 0, 0, 3, {0x40, 0x84, 0xce}},  // test sil, cl
    {Form::Popcnt, 0, 6, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xf1}},  // popcnt rsi, rcx
    {Form::Lzcnt, 0, 6, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xf1}},  // lzcnt rsi, rcx
    {Form::Tzcnt, 0, 6, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xf1}},  // tzcnt rsi, rcx
    {Form::Alu, 0, 6, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xce}},  // add rsi, rcx
    {Form::Alu32, 6, 6, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xce}},  // xor esi, ecx
    {Form::Cmov, 12, 6, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xf1}},  // cmovl rsi, rcx
    {Form::Mov, 0, 7, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x89, 0xcf}},  // mov rdi, rcx
    {Form::Mov32, 0, 7, 1, 255, 255, 1, 0, 0, 2, {0x89, 0xcf}},  // mov edi, ecx
    {Form::MovzxByte, 0, 7, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0xf9}},  // movzx edi, cl
    {Form::Imul, 0, 7, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xaf, 0xf9}},  // imul rdi, rcx
    {Form::Test, 0, 7, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x85, 0xcf}},  // test rdi, rcx
    {Form::Test32, 0, 7, 1, 255, 255, 1, 0, 0, 2, {0x85, 0xcf}},  // test edi, ecx
    {Form::TestByte, 0, 7, 1, 255, 255, 1, 0, 0, 3, {0x40, 0x84, 0xcf}},  // test dil, cl
    {Form::Popcnt, 0, 7, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xb8, 0xf9}},  // popcnt rdi, rcx
    {Form::Lzcnt, 0, 7, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbd, 0xf9}},  // lzcnt rdi, rcx
    {Form::Tzcnt, 0, 7, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x48, 0x0f, 0xbc, 0xf9}},  // tzcnt rdi, rcx
    {Form::Alu, 0, 7, 1, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xcf}},  // add rdi, rcx
    {Form::Alu32, 6, 7, 1, 255, 255, 1, 0, 0, 2, {0x31, 0xcf}},  // xor edi, ecx
    {Form::Cmov, 12, 7, 1, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xf9}},  // cmovl rdi, rcx
    {Form::Mov, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xc8}},  // mov r8, rcx
    {Form::Mov32, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xc8}},  // mov r8d, ecx
    {Form::MovzxByte, 0, 8, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xc1}},  // movzx r8d, cl
    {Form::Imul, 0, 8, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xc1}},  // imul r8, rcx
    {Form::Test, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xc8}},  // test r8, rcx
    {Form::Test32, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xc8}},  // test r8d, ecx
    {Form::TestByte, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xc8}},  // test r8b, cl
    {Form::Popcnt, 0, 8, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xc1}},  // popcnt r8, rcx
    {Form::Lzcnt, 0, 8, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xc1}},  // lzcnt r8, rcx
    {Form::Tzcnt, 0, 8, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xc1}},  // tzcnt r8, rcx
    {Form::Alu, 0, 8, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xc8}},  // add r8, rcx
    {Form::Alu32, 6, 8, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xc8}},  // xor r8d, ecx
    {Form::Cmov, 12, 8, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xc1}},  // cmovl r8, rcx
    {Form::Mov, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xc9}},  // mov r9, rcx
    {Form::Mov32, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xc9}},  // mov r9d, ecx
    {Form::MovzxByte, 0, 9, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xc9}},  // movzx r9d, cl
    {Form::Imul, 0, 9, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xc9}},  // imul r9, rcx
    {Form::Test, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xc9}},  // test r9, rcx
    {Form::Test32, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xc9}},  // test r9d, ecx
    {Form::TestByte, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xc9}},  // test r9b, cl
    {Form::Popcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xc9}},  // popcnt r9, rcx
    {Form::Lzcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xc9}},  // lzcnt r9, rcx
    {Form::Tzcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xc9}},  // tzcnt r9, rcx
    {Form::Alu, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xc9}},  // add r9, rcx
    {Form::Alu32, 6, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xc9}},  // xor r9d, ecx
    {Form::Cmov, 12, 9, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xc9}},  // cmovl r9, rcx
    {Form::Mov, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xca}},  // mov r10, rcx
    {Form::Mov32, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xca}},  // mov r10d, ecx
    {Form::MovzxByte, 0, 10, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xd1}},  // movzx r10d, cl
    {Form::Imul, 0, 10, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xd1}},  // imul r10, rcx
    {Form::Test, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xca}},  // test r10, rcx
    {Form::Test32, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xca}},  // test r10d, ecx
    {Form::TestByte, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xca}},  // test r10b, cl
    {Form::Popcnt, 0, 10, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xd1}},  // popcnt r10, rcx
    {Form::Lzcnt, 0, 10, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xd1}},  // lzcnt r10, rcx
    {Form::Tzcnt, 0, 10, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xd1}},  // tzcnt r10, rcx
    {Form::Alu, 0, 10, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xca}},  // add r10, rcx
    {Form::Alu32, 6, 10, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xca}},  // xor r10d, ecx
    {Form::Cmov, 12, 10, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xd1}},  // cmovl r10, rcx
    {Form::Mov, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xcb}},  // mov r11, rcx
    {Form::Mov32, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xcb}},  // mov r11d, ecx
    {Form::MovzxByte, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xd9}},  // movzx r11d, cl
    {Form::Imul, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xd9}},  // imul r11, rcx
    {Form::Test, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xcb}},  // test r11, rcx
    {Form::Test32, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xcb}},  // test r11d, ecx
    {Form::TestByte, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xcb}},  // test r11b, cl
    {Form::Popcnt, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xd9}},  // popcnt r11, rcx
    {Form::Lzcnt, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xd9}},  // lzcnt r11, rcx
    {Form::Tzcnt, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xd9}},  // tzcnt r11, rcx
    {Form::Alu, 0, 11, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xcb}},  // add r11, rcx
    {Form::Alu32, 6, 11, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xcb}},  // xor r11d, ecx
    {Form::Cmov, 12, 11, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xd9}},  // cmovl r11, rcx
    {Form::Mov, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xcc}},  // mov r12, rcx
    {Form::Mov32, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xcc}},  // mov r12d, ecx
    {Form::MovzxByte, 0, 12, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xe1}},  // movzx r12d, cl
    {Form::Imul, 0, 12, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xe1}},  // imul r12, rcx
    {Form::Test, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xcc}},  // test r12, rcx
    {Form::Test32, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xcc}},  // test r12d, ecx
    {Form::TestByte, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xcc}},  // test r12b, cl
    {Form::Popcnt, 0, 12, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xe1}},  // popcnt r12, rcx
    {Form::Lzcnt, 0, 12, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xe1}},  // lzcnt r12, rcx
    {Form::Tzcnt, 0, 12, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xe1}},  // tzcnt r12, rcx
    {Form::Alu, 0, 12, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xcc}},  // add r12, rcx
    {Form::Alu32, 6, 12, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xcc}},  // xor r12d, ecx
    {Form::Cmov, 12, 12, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xe1}},  // cmovl r12, rcx
    {Form::Mov, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xcd}},  // mov r13, rcx
    {Form::Mov32, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xcd}},  // mov r13d, ecx
    {Form::MovzxByte, 0, 13, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xe9}},  // movzx r13d, cl
    {Form::Imul, 0, 13, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xe9}},  // imul r13, rcx
    {Form::Test, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xcd}},  // test r13, rcx
    {Form::Test32, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xcd}},  // test r13d, ecx
    {Form::TestByte, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xcd}},  // test r13b, cl
    {Form::Popcnt, 0, 13, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xe9}},  // popcnt r13, rcx
    {Form::Lzcnt, 0, 13, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xe9}},  // lzcnt r13, rcx
    {Form::Tzcnt, 0, 13, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xe9}},  // tzcnt r13, rcx
    {Form::Alu, 0, 13, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xcd}},  // add r13, rcx
    {Form::Alu32, 6, 13, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xcd}},  // xor r13d, ecx
    {Form::Cmov, 12, 13, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xe9}},  // cmovl r13, rcx
    {Form::Mov, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xce}},  // mov r14, rcx
    {Form::Mov32, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xce}},  // mov r14d, ecx
    {Form::MovzxByte, 0, 14, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xf1}},  // movzx r14d, cl
    {Form::Imul, 0, 14, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xf1}},  // imul r14, rcx
    {Form::Test, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xce}},  // test r14, rcx
    {Form::Test32, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xce}},  // test r14d, ecx
    {Form::TestByte, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xce}},  // test r14b, cl
    {Form::Popcnt, 0, 14, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xf1}},  // popcnt r14, rcx
    {Form::Lzcnt, 0, 14, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xf1}},  // lzcnt r14, rcx
    {Form::Tzcnt, 0, 14, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xf1}},  // tzcnt r14, rcx
    {Form::Alu, 0, 14, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xce}},  // add r14, rcx
    {Form::Alu32, 6, 14, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xce}},  // xor r14d, ecx
    {Form::Cmov, 12, 14, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xf1}},  // cmovl r14, rcx
    {Form::Mov, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xcf}},  // mov r15, rcx
    {Form::Mov32, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xcf}},  // mov r15d, ecx
    {Form::MovzxByte, 0, 15, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xf9}},  // movzx r15d, cl
    {Form::Imul, 0, 15, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xf9}},  // imul r15, rcx
    {Form::Test, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xcf}},  // test r15, rcx
    {Form::Test32, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xcf}},  // test r15d, ecx
    {Form::TestByte, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xcf}},  // test r15b, cl
    {Form::Popcnt, 0, 15, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xf9}},  // popcnt r15, rcx
    {Form::Lzcnt, 0, 15, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xf9}},  // lzcnt r15, rcx
    {Form::Tzcnt, 0, 15, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xf9}},  // tzcnt r15, rcx
    {Form::Alu, 0, 15, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xcf}},  // add r15, rcx
    {Form::Alu32, 6, 15, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xcf}},  // xor r15d, ecx
    {Form::Cmov, 12, 15, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xf9}},  // cmovl r15, rcx
    {Form::Mov, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xc1}},  // mov r9, rax
    {Form::Mov32, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xc1}},  // mov r9d, eax
    {Form::MovzxByte, 0, 9, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xc8}},  // movzx r9d, al
    {Form::Imul, 0, 9, 0, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xc8}},  // imul r9, rax
    {Form::Test, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xc1}},  // test r9, rax
    {Form::Test32, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xc1}},  // test r9d, eax
    {Form::TestByte, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xc1}},  // test r9b, al
    {Form::Popcnt, 0, 9, 0, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xc8}},  // popcnt r9, rax
    {Form::Lzcnt, 0, 9, 0, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xc8}},  // lzcnt r9, rax
    {Form::Tzcnt, 0, 9, 0, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xc8}},  // tzcnt r9, rax
    {Form::Alu, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xc1}},  // add r9, rax
    {Form::Alu32, 6, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xc1}},  // xor r9d, eax
    {Form::Cmov, 12, 9, 0, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xc8}},  // cmovl r9, rax
    {Form::Mov, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xc9}},  // mov r9, rcx
    {Form::Mov32, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xc9}},  // mov r9d, ecx
    {Form::MovzxByte, 0, 9, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xc9}},  // movzx r9d, cl
    {Form::Imul, 0, 9, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xc9}},  // imul r9, rcx
    {Form::Test, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xc9}},  // test r9, rcx
    {Form::Test32, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xc9}},  // test r9d, ecx
    {Form::TestByte, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xc9}},  // test r9b, cl
    {Form::Popcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xc9}},  // popcnt r9, rcx
    {Form::Lzcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xc9}},  // lzcnt r9, rcx
    {Form::Tzcnt, 0, 9, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xc9}},  // tzcnt r9, rcx
    {Form::Alu, 0, 9, 1, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xc9}},  // add r9, rcx
    {Form::Alu32, 6, 9, 1, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xc9}},  // xor r9d, ecx
    {Form::Cmov, 12, 9, 1, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xc9}},  // cmovl r9, rcx
    {Form::Mov, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xd1}},  // mov r9, rdx
    {Form::Mov32, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xd1}},  // mov r9d, edx
    {Form::MovzxByte, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xca}},  // movzx r9d, dl
    {Form::Imul, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xca}},  // imul r9, rdx
    {Form::Test, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xd1}},  // test r9, rdx
    {Form::Test32, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xd1}},  // test r9d, edx
    {Form::TestByte, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xd1}},  // test r9b, dl
    {Form::Popcnt, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xca}},  // popcnt r9, rdx
    {Form::Lzcnt, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xca}},  // lzcnt r9, rdx
    {Form::Tzcnt, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xca}},  // tzcnt r9, rdx
    {Form::Alu, 0, 9, 2, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xd1}},  // add r9, rdx
    {Form::Alu32, 6, 9, 2, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xd1}},  // xor r9d, edx
    {Form::Cmov, 12, 9, 2, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xca}},  // cmovl r9, rdx
    {Form::Mov, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xd9}},  // mov r9, rbx
    {Form::Mov32, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xd9}},  // mov r9d, ebx
    {Form::MovzxByte, 0, 9, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xcb}},  // movzx r9d, bl
    {Form::Imul, 0, 9, 3, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xcb}},  // imul r9, rbx
    {Form::Test, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xd9}},  // test r9, rbx
    {Form::Test32, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xd9}},  // test r9d, ebx
    {Form::TestByte, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xd9}},  // test r9b, bl
    {Form::Popcnt, 0, 9, 3, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xcb}},  // popcnt r9, rbx
    {Form::Lzcnt, 0, 9, 3, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xcb}},  // lzcnt r9, rbx
    {Form::Tzcnt, 0, 9, 3, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xcb}},  // tzcnt r9, rbx
    {Form::Alu, 0, 9, 3, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xd9}},  // add r9, rbx
    {Form::Alu32, 6, 9, 3, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xd9}},  // xor r9d, ebx
    {Form::Cmov, 12, 9, 3, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xcb}},  // cmovl r9, rbx
    {Form::Mov, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xe1}},  // mov r9, rsp
    {Form::Mov32, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xe1}},  // mov r9d, esp
    {Form::MovzxByte, 0, 9, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xcc}},  // movzx r9d, spl
    {Form::Imul, 0, 9, 4, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xcc}},  // imul r9, rsp
    {Form::Test, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xe1}},  // test r9, rsp
    {Form::Test32, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xe1}},  // test r9d, esp
    {Form::TestByte, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xe1}},  // test r9b, spl
    {Form::Popcnt, 0, 9, 4, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xcc}},  // popcnt r9, rsp
    {Form::Lzcnt, 0, 9, 4, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xcc}},  // lzcnt r9, rsp
    {Form::Tzcnt, 0, 9, 4, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xcc}},  // tzcnt r9, rsp
    {Form::Alu, 0, 9, 4, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xe1}},  // add r9, rsp
    {Form::Alu32, 6, 9, 4, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xe1}},  // xor r9d, esp
    {Form::Cmov, 12, 9, 4, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xcc}},  // cmovl r9, rsp
    {Form::Mov, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xe9}},  // mov r9, rbp
    {Form::Mov32, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xe9}},  // mov r9d, ebp
    {Form::MovzxByte, 0, 9, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xcd}},  // movzx r9d, bpl
    {Form::Imul, 0, 9, 5, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xcd}},  // imul r9, rbp
    {Form::Test, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xe9}},  // test r9, rbp
    {Form::Test32, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xe9}},  // test r9d, ebp
    {Form::TestByte, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xe9}},  // test r9b, bpl
    {Form::Popcnt, 0, 9, 5, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xcd}},  // popcnt r9, rbp
    {Form::Lzcnt, 0, 9, 5, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xcd}},  // lzcnt r9, rbp
    {Form::Tzcnt, 0, 9, 5, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xcd}},  // tzcnt r9, rbp
    {Form::Alu, 0, 9, 5, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xe9}},  // add r9, rbp
    {Form::Alu32, 6, 9, 5, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xe9}},  // xor r9d, ebp
    {Form::Cmov, 12, 9, 5, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xcd}},  // cmovl r9, rbp
    {Form::Mov, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xf1}},  // mov r9, rsi
    {Form::Mov32, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xf1}},  // mov r9d, esi
    {Form::MovzxByte, 0, 9, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xce}},  // movzx r9d, sil
    {Form::Imul, 0, 9, 6, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xce}},  // imul r9, rsi
    {Form::Test, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xf1}},  // test r9, rsi
    {Form::Test32, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xf1}},  // test r9d, esi
    {Form::TestByte, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xf1}},  // test r9b, sil
    {Form::Popcnt, 0, 9, 6, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xce}},  // popcnt r9, rsi
    {Form::Lzcnt, 0, 9, 6, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xce}},  // lzcnt r9, rsi
    {Form::Tzcnt, 0, 9, 6, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xce}},  // tzcnt r9, rsi
    {Form::Alu, 0, 9, 6, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xf1}},  // add r9, rsi
    {Form::Alu32, 6, 9, 6, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xf1}},  // xor r9d, esi
    {Form::Cmov, 12, 9, 6, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xce}},  // cmovl r9, rsi
    {Form::Mov, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x49, 0x89, 0xf9}},  // mov r9, rdi
    {Form::Mov32, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x41, 0x89, 0xf9}},  // mov r9d, edi
    {Form::MovzxByte, 0, 9, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0xcf}},  // movzx r9d, dil
    {Form::Imul, 0, 9, 7, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xaf, 0xcf}},  // imul r9, rdi
    {Form::Test, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x49, 0x85, 0xf9}},  // test r9, rdi
    {Form::Test32, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x41, 0x85, 0xf9}},  // test r9d, edi
    {Form::TestByte, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x41, 0x84, 0xf9}},  // test r9b, dil
    {Form::Popcnt, 0, 9, 7, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xb8, 0xcf}},  // popcnt r9, rdi
    {Form::Lzcnt, 0, 9, 7, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbd, 0xcf}},  // lzcnt r9, rdi
    {Form::Tzcnt, 0, 9, 7, 255, 255, 1, 0, 0, 5, {0xf3, 0x4c, 0x0f, 0xbc, 0xcf}},  // tzcnt r9, rdi
    {Form::Alu, 0, 9, 7, 255, 255, 1, 0, 0, 3, {0x49, 0x01, 0xf9}},  // add r9, rdi
    {Form::Alu32, 6, 9, 7, 255, 255, 1, 0, 0, 3, {0x41, 0x31, 0xf9}},  // xor r9d, edi
    {Form::Cmov, 12, 9, 7, 255, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0x4c, 0xcf}},  // cmovl r9, rdi
    {Form::Mov, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xc1}},  // mov r9, r8
    {Form::Mov32, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xc1}},  // mov r9d, r8d
    {Form::MovzxByte, 0, 9, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xc8}},  // movzx r9d, r8b
    {Form::Imul, 0, 9, 8, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xc8}},  // imul r9, r8
    {Form::Test, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xc1}},  // test r9, r8
    {Form::Test32, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xc1}},  // test r9d, r8d
    {Form::TestByte, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xc1}},  // test r9b, r8b
    {Form::Popcnt, 0, 9, 8, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xc8}},  // popcnt r9, r8
    {Form::Lzcnt, 0, 9, 8, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xc8}},  // lzcnt r9, r8
    {Form::Tzcnt, 0, 9, 8, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xc8}},  // tzcnt r9, r8
    {Form::Alu, 0, 9, 8, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xc1}},  // add r9, r8
    {Form::Alu32, 6, 9, 8, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xc1}},  // xor r9d, r8d
    {Form::Cmov, 12, 9, 8, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xc8}},  // cmovl r9, r8
    {Form::Mov, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xc9}},  // mov r9, r9
    {Form::Mov32, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xc9}},  // mov r9d, r9d
    {Form::MovzxByte, 0, 9, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xc9}},  // movzx r9d, r9b
    {Form::Imul, 0, 9, 9, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xc9}},  // imul r9, r9
    {Form::Test, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xc9}},  // test r9, r9
    {Form::Test32, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xc9}},  // test r9d, r9d
    {Form::TestByte, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xc9}},  // test r9b, r9b
    {Form::Popcnt, 0, 9, 9, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xc9}},  // popcnt r9, r9
    {Form::Lzcnt, 0, 9, 9, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xc9}},  // lzcnt r9, r9
    {Form::Tzcnt, 0, 9, 9, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xc9}},  // tzcnt r9, r9
    {Form::Alu, 0, 9, 9, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xc9}},  // add r9, r9
    {Form::Alu32, 6, 9, 9, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xc9}},  // xor r9d, r9d
    {Form::Cmov, 12, 9, 9, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xc9}},  // cmovl r9, r9
    {Form::Mov, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xd1}},  // mov r9, r10
    {Form::Mov32, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xd1}},  // mov r9d, r10d
    {Form::MovzxByte, 0, 9, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xca}},  // movzx r9d, r10b
    {Form::Imul, 0, 9, 10, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xca}},  // imul r9, r10
    {Form::Test, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xd1}},  // test r9, r10
    {Form::Test32, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xd1}},  // test r9d, r10d
    {Form::TestByte, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xd1}},  // test r9b, r10b
    {Form::Popcnt, 0, 9, 10, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xca}},  // popcnt r9, r10
    {Form::Lzcnt, 0, 9, 10, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xca}},  // lzcnt r9, r10
    {Form::Tzcnt, 0, 9, 10, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xca}},  // tzcnt r9, r10
    {Form::Alu, 0, 9, 10, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xd1}},  // add r9, r10
    {Form::Alu32, 6, 9, 10, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xd1}},  // xor r9d, r10d
    {Form::Cmov, 12, 9, 10, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xca}},  // cmovl r9, r10
    {Form::Mov, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xd9}},  // mov r9, r11
    {Form::Mov32, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xd9}},  // mov r9d, r11d
    {Form::MovzxByte, 0, 9, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xcb}},  // movzx r9d, r11b
    {Form::Imul, 0, 9, 11, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xcb}},  // imul r9, r11
    {Form::Test, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xd9}},  // test r9, r11
    {Form::Test32, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xd9}},  // test r9d, r11d
    {Form::TestByte, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xd9}},  // test r9b, r11b
    {Form::Popcnt, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xcb}},  // popcnt r9, r11
    {Form::Lzcnt, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xcb}},  // lzcnt r9, r11
    {Form::Tzcnt, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xcb}},  // tzcnt r9, r11
    {Form::Alu, 0, 9, 11, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xd9}},  // add r9, r11
    {Form::Alu32, 6, 9, 11, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xd9}},  // xor r9d, r11d
    {Form::Cmov, 12, 9, 11, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xcb}},  // cmovl r9, r11
    {Form::Mov, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xe1}},  // mov r9, r12
    {Form::Mov32, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xe1}},  // mov r9d, r12d
    {Form::MovzxByte, 0, 9, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xcc}},  // movzx r9d, r12b
    {Form::Imul, 0, 9, 12, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xcc}},  // imul r9, r12
    {Form::Test, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xe1}},  // test r9, r12
    {Form::Test32, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xe1}},  // test r9d, r12d
    {Form::TestByte, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xe1}},  // test r9b, r12b
    {Form::Popcnt, 0, 9, 12, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xcc}},  // popcnt r9, r12
    {Form::Lzcnt, 0, 9, 12, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xcc}},  // lzcnt r9, r12
    {Form::Tzcnt, 0, 9, 12, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xcc}},  // tzcnt r9, r12
    {Form::Alu, 0, 9, 12, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xe1}},  // add r9, r12
    {Form::Alu32, 6, 9, 12, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xe1}},  // xor r9d, r12d
    {Form::Cmov, 12, 9, 12, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xcc}},  // cmovl r9, r12
    {Form::Mov, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xe9}},  // mov r9, r13
    {Form::Mov32, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xe9}},  // mov r9d, r13d
    {Form::MovzxByte, 0, 9, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xcd}},  // movzx r9d, r13b
    {Form::Imul, 0, 9, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xcd}},  // imul r9, r13
    {Form::Test, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xe9}},  // test r9, r13
    {Form::Test32, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xe9}},  // test r9d, r13d
    {Form::TestByte, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xe9}},  // test r9b, r13b
    {Form::Popcnt, 0, 9, 13, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xcd}},  // popcnt r9, r13
    {Form::Lzcnt, 0, 9, 13, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xcd}},  // lzcnt r9, r13
    {Form::Tzcnt, 0, 9, 13, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xcd}},  // tzcnt r9, r13
    {Form::Alu, 0, 9, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xe9}},  // add r9, r13
    {Form::Alu32, 6, 9, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xe9}},  // xor r9d, r13d
    {Form::Cmov, 12, 9, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xcd}},  // cmovl r9, r13
    {Form::Mov, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xf1}},  // mov r9, r14
    {Form::Mov32, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xf1}},  // mov r9d, r14d
    {Form::MovzxByte, 0, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xce}},  // movzx r9d, r14b
    {Form::Imul, 0, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xce}},  // imul r9, r14
    {Form::Test, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xf1}},  // test r9, r14
    {Form::Test32, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xf1}},  // test r9d, r14d
    {Form::TestByte, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xf1}},  // test r9b, r14b
    {Form::Popcnt, 0, 9, 14, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xce}},  // popcnt r9, r14
    {Form::Lzcnt, 0, 9, 14, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xce}},  // lzcnt r9, r14
    {Form::Tzcnt, 0, 9, 14, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xce}},  // tzcnt r9, r14
    {Form::Alu, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xf1}},  // add r9, r14
    {Form::Alu32, 6, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xf1}},  // xor r9d, r14d
    {Form::Cmov, 12, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xce}},  // cmovl r9, r14
    {Form::Mov, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x4d, 0x89, 0xf9}},  // mov r9, r15
    {Form::Mov32, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x45, 0x89, 0xf9}},  // mov r9d, r15d
    {Form::MovzxByte, 0, 9, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0xb6, 0xcf}},  // movzx r9d, r15b
    {Form::Imul, 0, 9, 15, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0xaf, 0xcf}},  // imul r9, r15
    {Form::Test, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x4d, 0x85, 0xf9}},  // test r9, r15
    {Form::Test32, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x45, 0x85, 0xf9}},  // test r9d, r15d
    {Form::TestByte, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x45, 0x84, 0xf9}},  // test r9b, r15b
    {Form::Popcnt, 0, 9, 15, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xb8, 0xcf}},  // popcnt r9, r15
    {Form::Lzcnt, 0, 9, 15, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbd, 0xcf}},  // lzcnt r9, r15
    {Form::Tzcnt, 0, 9, 15, 255, 255, 1, 0, 0, 5, {0xf3, 0x4d, 0x0f, 0xbc, 0xcf}},  // tzcnt r9, r15
    {Form::Alu, 0, 9, 15, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xf9}},  // add r9, r15
    {Form::Alu32, 6, 9, 15, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xf9}},  // xor r9d, r15d
    {Form::Cmov, 12, 9, 15, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xcf}},  // cmovl r9, r15
    {Form::Alu, 0, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xd8}},  // add rax, rbx
    {Form::Alu32, 0, 0, 3, 255, 255, 1, 0, 0, 2, {0x01, 0xd8}},  // add eax, ebx
    {Form::Alu, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xf1}},  // add r9, r14
    {Form::Alu32, 0, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x01, 0xf1}},  // add r9d, r14d
    {Form::Alu, 0, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x01, 0xec}},  // add rsp, rbp
    {Form::Alu32, 0, 4, 5, 255, 255, 1, 0, 0, 2, {0x01, 0xec}},  // add esp, ebp
    {Form::Alu, 0, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x01, 0xec}},  // add r12, r13
    {Form::Alu32, 0, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x01, 0xec}},  // add r12d, r13d
    {Form::Alu, 0, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x01, 0xc7}},  // add rdi, r8
    {Form::Alu32, 0, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x01, 0xc7}},  // add edi, r8d
    {Form::Alu, 1, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x09, 0xd8}},  // or rax, rbx
    {Form::Alu32, 1, 0, 3, 255, 255, 1, 0, 0, 2, {0x09, 0xd8}},  // or eax, ebx
    {Form::Alu, 1, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x09, 0xf1}},  // or r9, r14
    {Form::Alu32, 1, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x09, 0xf1}},  // or r9d, r14d
    {Form::Alu, 1, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x09, 0xec}},  // or rsp, rbp
    {Form::Alu32, 1, 4, 5, 255, 255, 1, 0, 0, 2, {0x09, 0xec}},  // or esp, ebp
    {Form::Alu, 1, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x09, 0xec}},  // or r12, r13
    {Form::Alu32, 1, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x09, 0xec}},  // or r12d, r13d
    {Form::Alu, 1, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x09, 0xc7}},  // or rdi, r8
    {Form::Alu32, 1, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x09, 0xc7}},  // or edi, r8d
    {Form::Alu, 2, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x11, 0xd8}},  // adc rax, rbx
    {Form::Alu32, 2, 0, 3, 255, 255, 1, 0, 0, 2, {0x11, 0xd8}},  // adc eax, ebx
    {Form::Alu, 2, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x11, 0xf1}},  // adc r9, r14
    {Form::Alu32, 2, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x11, 0xf1}},  // adc r9d, r14d
    {Form::Alu, 2, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x11, 0xec}},  // adc rsp, rbp
    {Form::Alu32, 2, 4, 5, 255, 255, 1, 0, 0, 2, {0x11, 0xec}},  // adc esp, ebp
    {Form::Alu, 2, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x11, 0xec}},  // adc r12, r13
    {Form::Alu32, 2, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x11, 0xec}},  // adc r12d, r13d
    {Form::Alu, 2, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x11, 0xc7}},  // adc rdi, r8
    {Form::Alu32, 2, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x11, 0xc7}},  // adc edi, r8d
    {Form::Alu, 3, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x19, 0xd8}},  // sbb rax, rbx
    {Form::Alu32, 3, 0, 3, 255, 255, 1, 0, 0, 2, {0x19, 0xd8}},  // sbb eax, ebx
    {Form::Alu, 3, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x19, 0xf1}},  // sbb r9, r14
    {Form::Alu32, 3, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x19, 0xf1}},  // sbb r9d, r14d
    {Form::Alu, 3, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x19, 0xec}},  // sbb rsp, rbp
    {Form::Alu32, 3, 4, 5, 255, 255, 1, 0, 0, 2, {0x19, 0xec}},  // sbb esp, ebp
    {Form::Alu, 3, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x19, 0xec}},  // sbb r12, r13
    {Form::Alu32, 3, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x19, 0xec}},  // sbb r12d, r13d
    {Form::Alu, 3, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x19, 0xc7}},  // sbb rdi, r8
    {Form::Alu32, 3, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x19, 0xc7}},  // sbb edi, r8d
    {Form::Alu, 4, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x21, 0xd8}},  // and rax, rbx
    {Form::Alu32, 4, 0, 3, 255, 255, 1, 0, 0, 2, {0x21, 0xd8}},  // and eax, ebx
    {Form::Alu, 4, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x21, 0xf1}},  // and r9, r14
    {Form::Alu32, 4, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x21, 0xf1}},  // and r9d, r14d
    {Form::Alu, 4, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x21, 0xec}},  // and rsp, rbp
    {Form::Alu32, 4, 4, 5, 255, 255, 1, 0, 0, 2, {0x21, 0xec}},  // and esp, ebp
    {Form::Alu, 4, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x21, 0xec}},  // and r12, r13
    {Form::Alu32, 4, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x21, 0xec}},  // and r12d, r13d
    {Form::Alu, 4, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x21, 0xc7}},  // and rdi, r8
    {Form::Alu32, 4, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x21, 0xc7}},  // and edi, r8d
    {Form::Alu, 5, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x29, 0xd8}},  // sub rax, rbx
    {Form::Alu32, 5, 0, 3, 255, 255, 1, 0, 0, 2, {0x29, 0xd8}},  // sub eax, ebx
    {Form::Alu, 5, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x29, 0xf1}},  // sub r9, r14
    {Form::Alu32, 5, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x29, 0xf1}},  // sub r9d, r14d
    {Form::Alu, 5, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x29, 0xec}},  // sub rsp, rbp
    {Form::Alu32, 5, 4, 5, 255, 255, 1, 0, 0, 2, {0x29, 0xec}},  // sub esp, ebp
    {Form::Alu, 5, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x29, 0xec}},  // sub r12, r13
    {Form::Alu32, 5, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x29, 0xec}},  // sub r12d, r13d
    {Form::Alu, 5, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x29, 0xc7}},  // sub rdi, r8
    {Form::Alu32, 5, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x29, 0xc7}},  // sub edi, r8d
    {Form::Alu, 6, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x31, 0xd8}},  // xor rax, rbx
    {Form::Alu32, 6, 0, 3, 255, 255, 1, 0, 0, 2, {0x31, 0xd8}},  // xor eax, ebx
    {Form::Alu, 6, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x31, 0xf1}},  // xor r9, r14
    {Form::Alu32, 6, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xf1}},  // xor r9d, r14d
    {Form::Alu, 6, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x31, 0xec}},  // xor rsp, rbp
    {Form::Alu32, 6, 4, 5, 255, 255, 1, 0, 0, 2, {0x31, 0xec}},  // xor esp, ebp
    {Form::Alu, 6, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x31, 0xec}},  // xor r12, r13
    {Form::Alu32, 6, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x31, 0xec}},  // xor r12d, r13d
    {Form::Alu, 6, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x31, 0xc7}},  // xor rdi, r8
    {Form::Alu32, 6, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x31, 0xc7}},  // xor edi, r8d
    {Form::Alu, 7, 0, 3, 255, 255, 1, 0, 0, 3, {0x48, 0x39, 0xd8}},  // cmp rax, rbx
    {Form::Alu32, 7, 0, 3, 255, 255, 1, 0, 0, 2, {0x39, 0xd8}},  // cmp eax, ebx
    {Form::Alu, 7, 9, 14, 255, 255, 1, 0, 0, 3, {0x4d, 0x39, 0xf1}},  // cmp r9, r14
    {Form::Alu32, 7, 9, 14, 255, 255, 1, 0, 0, 3, {0x45, 0x39, 0xf1}},  // cmp r9d, r14d
    {Form::Alu, 7, 4, 5, 255, 255, 1, 0, 0, 3, {0x48, 0x39, 0xec}},  // cmp rsp, rbp
    {Form::Alu32, 7, 4, 5, 255, 255, 1, 0, 0, 2, {0x39, 0xec}},  // cmp esp, ebp
    {Form::Alu, 7, 12, 13, 255, 255, 1, 0, 0, 3, {0x4d, 0x39, 0xec}},  // cmp r12, r13
    {Form::Alu32, 7, 12, 13, 255, 255, 1, 0, 0, 3, {0x45, 0x39, 0xec}},  // cmp r12d, r13d
    {Form::Alu, 7, 7, 8, 255, 255, 1, 0, 0, 3, {0x4c, 0x39, 0xc7}},  // cmp rdi, r8
    {Form::Alu32, 7, 7, 8, 255, 255, 1, 0, 0, 3, {0x44, 0x39, 0xc7}},  // cmp edi, r8d
    {Form::Cmov, 0, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x40, 0xc3}},  // cmovo rax, rbx
    {Form::Cmov, 0, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x40, 0xce}},  // cmovo r9, r14
    {Form::Cmov, 0, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x40, 0xe5}},  // cmovo rsp, rbp
    {Form::Cmov, 0, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x40, 0xe5}},  // cmovo r12, r13
    {Form::Cmov, 0, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x40, 0xf8}},  // cmovo rdi, r8
    {Form::Set, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x90, 0xc1}},  // seto cl
    {Form::Cmov, 1, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x41, 0xc3}},  // cmovno rax, rbx
    {Form::Cmov, 1, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x41, 0xce}},  // cmovno r9, r14
    {Form::Cmov, 1, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x41, 0xe5}},  // cmovno rsp, rbp
    {Form::Cmov, 1, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x41, 0xe5}},  // cmovno r12, r13
    {Form::Cmov, 1, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x41, 0xf8}},  // cmovno rdi, r8
    {Form::Set, 1, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x91, 0xc1}},  // setno cl
    {Form::Cmov, 2, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x42, 0xc3}},  // cmovb rax, rbx
    {Form::Cmov, 2, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x42, 0xce}},  // cmovb r9, r14
    {Form::Cmov, 2, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x42, 0xe5}},  // cmovb rsp, rbp
    {Form::Cmov, 2, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x42, 0xe5}},  // cmovb r12, r13
    {Form::Cmov, 2, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x42, 0xf8}},  // cmovb rdi, r8
    {Form::Set, 2, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x92, 0xc1}},  // setb cl
    {Form::Cmov, 3, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x43, 0xc3}},  // cmovae rax, rbx
    {Form::Cmov, 3, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x43, 0xce}},  // cmovae r9, r14
    {Form::Cmov, 3, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x43, 0xe5}},  // cmovae rsp, rbp
    {Form::Cmov, 3, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x43, 0xe5}},  // cmovae r12, r13
    {Form::Cmov, 3, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x43, 0xf8}},  // cmovae rdi, r8
    {Form::Set, 3, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x93, 0xc1}},  // setae cl
    {Form::Cmov, 4, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x44, 0xc3}},  // cmove rax, rbx
    {Form::Cmov, 4, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x44, 0xce}},  // cmove r9, r14
    {Form::Cmov, 4, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x44, 0xe5}},  // cmove rsp, rbp
    {Form::Cmov, 4, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x44, 0xe5}},  // cmove r12, r13
    {Form::Cmov, 4, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x44, 0xf8}},  // cmove rdi, r8
    {Form::Set, 4, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x94, 0xc1}},  // sete cl
    {Form::Cmov, 5, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x45, 0xc3}},  // cmovne rax, rbx
    {Form::Cmov, 5, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x45, 0xce}},  // cmovne r9, r14
    {Form::Cmov, 5, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x45, 0xe5}},  // cmovne rsp, rbp
    {Form::Cmov, 5, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x45, 0xe5}},  // cmovne r12, r13
    {Form::Cmov, 5, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x45, 0xf8}},  // cmovne rdi, r8
    {Form::Set, 5, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x95, 0xc1}},  // setne cl
    {Form::Cmov, 6, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x46, 0xc3}},  // cmovbe rax, rbx
    {Form::Cmov, 6, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x46, 0xce}},  // cmovbe r9, r14
    {Form::Cmov, 6, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x46, 0xe5}},  // cmovbe rsp, rbp
    {Form::Cmov, 6, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x46, 0xe5}},  // cmovbe r12, r13
    {Form::Cmov, 6, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x46, 0xf8}},  // cmovbe rdi, r8
    {Form::Set, 6, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x96, 0xc1}},  // setbe cl
    {Form::Cmov, 7, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x47, 0xc3}},  // cmova rax, rbx
    {Form::Cmov, 7, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x47, 0xce}},  // cmova r9, r14
    {Form::Cmov, 7, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x47, 0xe5}},  // cmova rsp, rbp
    {Form::Cmov, 7, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x47, 0xe5}},  // cmova r12, r13
    {Form::Cmov, 7, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x47, 0xf8}},  // cmova rdi, r8
    {Form::Set, 7, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x97, 0xc1}},  // seta cl
    {Form::Cmov, 8, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x48, 0xc3}},  // cmovs rax, rbx
    {Form::Cmov, 8, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x48, 0xce}},  // cmovs r9, r14
    {Form::Cmov, 8, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x48, 0xe5}},  // cmovs rsp, rbp
    {Form::Cmov, 8, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x48, 0xe5}},  // cmovs r12, r13
    {Form::Cmov, 8, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x48, 0xf8}},  // cmovs rdi, r8
    {Form::Set, 8, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x98, 0xc1}},  // sets cl
    {Form::Cmov, 9, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x49, 0xc3}},  // cmovns rax, rbx
    {Form::Cmov, 9, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x49, 0xce}},  // cmovns r9, r14
    {Form::Cmov, 9, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x49, 0xe5}},  // cmovns rsp, rbp
    {Form::Cmov, 9, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x49, 0xe5}},  // cmovns r12, r13
    {Form::Cmov, 9, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x49, 0xf8}},  // cmovns rdi, r8
    {Form::Set, 9, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x99, 0xc1}},  // setns cl
    {Form::Cmov, 10, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4a, 0xc3}},  // cmovp rax, rbx
    {Form::Cmov, 10, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4a, 0xce}},  // cmovp r9, r14
    {Form::Cmov, 10, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4a, 0xe5}},  // cmovp rsp, rbp
    {Form::Cmov, 10, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4a, 0xe5}},  // cmovp r12, r13
    {Form::Cmov, 10, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4a, 0xf8}},  // cmovp rdi, r8
    {Form::Set, 10, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9a, 0xc1}},  // setp cl
    {Form::Cmov, 11, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4b, 0xc3}},  // cmovnp rax, rbx
    {Form::Cmov, 11, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4b, 0xce}},  // cmovnp r9, r14
    {Form::Cmov, 11, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4b, 0xe5}},  // cmovnp rsp, rbp
    {Form::Cmov, 11, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4b, 0xe5}},  // cmovnp r12, r13
    {Form::Cmov, 11, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4b, 0xf8}},  // cmovnp rdi, r8
    {Form::Set, 11, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9b, 0xc1}},  // setnp cl
    {Form::Cmov, 12, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xc3}},  // cmovl rax, rbx
    {Form::Cmov, 12, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xce}},  // cmovl r9, r14
    {Form::Cmov, 12, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4c, 0xe5}},  // cmovl rsp, rbp
    {Form::Cmov, 12, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4c, 0xe5}},  // cmovl r12, r13
    {Form::Cmov, 12, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4c, 0xf8}},  // cmovl rdi, r8
    {Form::Set, 12, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9c, 0xc1}},  // setl cl
    {Form::Cmov, 13, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4d, 0xc3}},  // cmovge rax, rbx
    {Form::Cmov, 13, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4d, 0xce}},  // cmovge r9, r14
    {Form::Cmov, 13, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4d, 0xe5}},  // cmovge rsp, rbp
    {Form::Cmov, 13, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4d, 0xe5}},  // cmovge r12, r13
    {Form::Cmov, 13, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4d, 0xf8}},  // cmovge rdi, r8
    {Form::Set, 13, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9d, 0xc1}},  // setge cl
    {Form::Cmov, 14, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4e, 0xc3}},  // cmovle rax, rbx
    {Form::Cmov, 14, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4e, 0xce}},  // cmovle r9, r14
    {Form::Cmov, 14, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4e, 0xe5}},  // cmovle rsp, rbp
    {Form::Cmov, 14, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4e, 0xe5}},  // cmovle r12, r13
    {Form::Cmov, 14, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4e, 0xf8}},  // cmovle rdi, r8
    {Form::Set, 14, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9e, 0xc1}},  // setle cl
    {Form::Cmov, 15, 0, 3, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4f, 0xc3}},  // cmovg rax, rbx
    {Form::Cmov, 15, 9, 14, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4f, 0xce}},  // cmovg r9, r14
    {Form::Cmov, 15, 4, 5, 255, 255, 1, 0, 0, 4, {0x48, 0x0f, 0x4f, 0xe5}},  // cmovg rsp, rbp
    {Form::Cmov, 15, 12, 13, 255, 255, 1, 0, 0, 4, {0x4d, 0x0f, 0x4f, 0xe5}},  // cmovg r12, r13
    {Form::Cmov, 15, 7, 8, 255, 255, 1, 0, 0, 4, {0x49, 0x0f, 0x4f, 0xf8}},  // cmovg rdi, r8
    {Form::Set, 15, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9f, 0xc1}},  // setg cl
    {Form::Set, 12, 0, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9c, 0xc0}},  // setl al
    {Form::MovImm32, 0, 0, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc0, 0xfb, 0xff, 0xff, 0xff}},  // mov rax, -5
    {Form::MovImm32, 0, 0, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc0, 0xff, 0xff, 0xff, 0x7f}},  // mov rax, 2147483647
    {Form::MovImmU32, 0, 0, 0, 255, 255, 1, 0, 2309737967, 5, {0xb8, 0xef, 0xcd, 0xab, 0x89}},  // mov eax, 0x89abcdef
    {Form::MovImm64, 0, 0, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xb8, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rax, 0x123456789abcdef0
    {Form::Neg, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd8}},  // neg rax
    {Form::Not, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd0}},  // not rax
    {Form::Inc, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc0}},  // inc rax
    {Form::Dec, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc8}},  // dec rax
    {Form::Idiv, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf8}},  // idiv rax
    {Form::Div, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf0}},  // div rax
    {Form::ImulWide, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xe8}},  // imul rax
    {Form::Div32, 0, 0, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf0}},  // div eax
    {Form::Bswap, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xc8}},  // bswap rax
    {Form::CallReg, 0, 0, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd0}},  // call rax
    {Form::Push, 0, 0, 0, 255, 255, 1, 0, 0, 1, {0x50}},  // push rax
    {Form::Pop, 0, 0, 0, 255, 255, 1, 0, 0, 1, {0x58}},  // pop rax
    {Form::TestImm, 0, 0, 0, 255, 255, 1, 0, 4660, 6, {0x48, 0xa9, 0x34, 0x12, 0x00, 0x00}},  // test rax, 0x1234
    {Form::AluImm, 0, 0, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc0, 0x05}},  // add rax, 5
    {Form::AluImm, 0, 0, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc0, 0x80}},  // add rax, -128
    {Form::AluImm, 7, 0, 0, 255, 255, 1, 0, 74565, 6, {0x48, 0x3d, 0x45, 0x23, 0x01, 0x00}},  // cmp rax, 0x12345
    {Form::ImulImm, 0, 0, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xc1, 0x07}},  // imul rax, rcx, 7
    {Form::ImulImm, 0, 1, 0, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xc8, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rax, -0x12345
    {Form::ShiftCl, 0, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc0}},  // rol rax, cl
    {Form::ShiftImm, 0, 0, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc0}},  // rol rax, 1
    {Form::ShiftImm, 0, 0, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc0, 0x3f}},  // rol rax, 63
    {Form::ShiftCl, 1, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc8}},  // ror rax, cl
    {Form::ShiftImm, 1, 0, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc8}},  // ror rax, 1
    {Form::ShiftImm, 1, 0, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc8, 0x3f}},  // ror rax, 63
    {Form::ShiftCl, 4, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe0}},  // shl rax, cl
    {Form::ShiftImm, 4, 0, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe0}},  // shl rax, 1
    {Form::ShiftImm, 4, 0, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe0, 0x3f}},  // shl rax, 63
    {Form::ShiftCl, 5, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe8}},  // shr rax, cl
    {Form::ShiftImm, 5, 0, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe8}},  // shr rax, 1
    {Form::ShiftImm, 5, 0, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe8, 0x3f}},  // shr rax, 63
    {Form::ShiftCl, 7, 0, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xf8}},  // sar rax, cl
    {Form::ShiftImm, 7, 0, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xf8}},  // sar rax, 1
    {Form::ShiftImm, 7, 0, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xf8, 0x3f}},  // sar rax, 63
    {Form::Set, 12, 1, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9c, 0xc1}},  // setl cl
    {Form::MovImm32, 0, 1, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc1, 0xfb, 0xff, 0xff, 0xff}},  // mov rcx, -5
    {Form::MovImm32, 0, 1, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc1, 0xff, 0xff, 0xff, 0x7f}},  // mov rcx, 2147483647
    {Form::MovImmU32, 0, 1, 0, 255, 255, 1, 0, 2309737967, 5, {0xb9, 0xef, 0xcd, 0xab, 0x89}},  // mov ecx, 0x89abcdef
    {Form::MovImm64, 0, 1, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xb9, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rcx, 0x123456789abcdef0
    {Form::Neg, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd9}},  // neg rcx
    {Form::Not, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd1}},  // not rcx
    {Form::Inc, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc1}},  // inc rcx
    {Form::Dec, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc9}},  // dec rcx
    {Form::Idiv, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf9}},  // idiv rcx
    {Form::Div, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf1}},  // div rcx
    {Form::ImulWide, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xe9}},  // imul rcx
    {Form::Div32, 0, 1, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf1}},  // div ecx
    {Form::Bswap, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xc9}},  // bswap rcx
    {Form::CallReg, 0, 1, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd1}},  // call rcx
    {Form::Push, 0, 1, 0, 255, 255, 1, 0, 0, 1, {0x51}},  // push rcx
    {Form::Pop, 0, 1, 0, 255, 255, 1, 0, 0, 1, {0x59}},  // pop rcx
    {Form::TestImm, 0, 1, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc1, 0x34, 0x12, 0x00, 0x00}},  // test rcx, 0x1234
    {Form::AluImm, 0, 1, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc1, 0x05}},  // add rcx, 5
    {Form::AluImm, 0, 1, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc1, 0x80}},  // add rcx, -128
    {Form::AluImm, 7, 1, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xf9, 0x45, 0x23, 0x01, 0x00}},  // cmp rcx, 0x12345
    {Form::ImulImm, 0, 1, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xc9, 0x07}},  // imul rcx, rcx, 7
    {Form::ImulImm, 0, 1, 1, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xc9, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rcx, -0x12345
    {Form::ShiftCl, 0, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc1}},  // rol rcx, cl
    {Form::ShiftImm, 0, 1, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc1}},  // rol rcx, 1
    {Form::ShiftImm, 0, 1, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc1, 0x3f}},  // rol rcx, 63
    {Form::ShiftCl, 1, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc9}},  // ror rcx, cl
    {Form::ShiftImm, 1, 1, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc9}},  // ror rcx, 1
    {Form::ShiftImm, 1, 1, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc9, 0x3f}},  // ror rcx, 63
    {Form::ShiftCl, 4, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe1}},  // shl rcx, cl
    {Form::ShiftImm, 4, 1, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe1}},  // shl rcx, 1
    {Form::ShiftImm, 4, 1, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe1, 0x3f}},  // shl rcx, 63
    {Form::ShiftCl, 5, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe9}},  // shr rcx, cl
    {Form::ShiftImm, 5, 1, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe9}},  // shr rcx, 1
    {Form::ShiftImm, 5, 1, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe9, 0x3f}},  // shr rcx, 63
    {Form::ShiftCl, 7, 1, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xf9}},  // sar rcx, cl
    {Form::ShiftImm, 7, 1, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xf9}},  // sar rcx, 1
    {Form::ShiftImm, 7, 1, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xf9, 0x3f}},  // sar rcx, 63
    {Form::Set, 12, 2, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9c, 0xc2}},  // setl dl
    {Form::MovImm32, 0, 2, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc2, 0xfb, 0xff, 0xff, 0xff}},  // mov rdx, -5
    {Form::MovImm32, 0, 2, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc2, 0xff, 0xff, 0xff, 0x7f}},  // mov rdx, 2147483647
    {Form::MovImmU32, 0, 2, 0, 255, 255, 1, 0, 2309737967, 5, {0xba, 0xef, 0xcd, 0xab, 0x89}},  // mov edx, 0x89abcdef
    {Form::MovImm64, 0, 2, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xba, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rdx, 0x123456789abcdef0
    {Form::Neg, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xda}},  // neg rdx
    {Form::Not, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd2}},  // not rdx
    {Form::Inc, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc2}},  // inc rdx
    {Form::Dec, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xca}},  // dec rdx
    {Form::Idiv, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xfa}},  // idiv rdx
    {Form::Div, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf2}},  // div rdx
    {Form::ImulWide, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xea}},  // imul rdx
    {Form::Div32, 0, 2, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf2}},  // div edx
    {Form::Bswap, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xca}},  // bswap rdx
    {Form::CallReg, 0, 2, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd2}},  // call rdx
    {Form::Push, 0, 2, 0, 255, 255, 1, 0, 0, 1, {0x52}},  // push rdx
    {Form::Pop, 0, 2, 0, 255, 255, 1, 0, 0, 1, {0x5a}},  // pop rdx
    {Form::TestImm, 0, 2, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc2, 0x34, 0x12, 0x00, 0x00}},  // test rdx, 0x1234
    {Form::AluImm, 0, 2, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc2, 0x05}},  // add rdx, 5
    {Form::AluImm, 0, 2, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc2, 0x80}},  // add rdx, -128
    {Form::AluImm, 7, 2, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xfa, 0x45, 0x23, 0x01, 0x00}},  // cmp rdx, 0x12345
    {Form::ImulImm, 0, 2, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xd1, 0x07}},  // imul rdx, rcx, 7
    {Form::ImulImm, 0, 1, 2, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xca, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rdx, -0x12345
    {Form::ShiftCl, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc2}},  // rol rdx, cl
    {Form::ShiftImm, 0, 2, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc2}},  // rol rdx, 1
    {Form::ShiftImm, 0, 2, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc2, 0x3f}},  // rol rdx, 63
    {Form::ShiftCl, 1, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xca}},  // ror rdx, cl
    {Form::ShiftImm, 1, 2, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xca}},  // ror rdx, 1
    {Form::ShiftImm, 1, 2, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xca, 0x3f}},  // ror rdx, 63
    {Form::ShiftCl, 4, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe2}},  // shl rdx, cl
    {Form::ShiftImm, 4, 2, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe2}},  // shl rdx, 1
    {Form::ShiftImm, 4, 2, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe2, 0x3f}},  // shl rdx, 63
    {Form::ShiftCl, 5, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xea}},  // shr rdx, cl
    {Form::ShiftImm, 5, 2, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xea}},  // shr rdx, 1
    {Form::ShiftImm, 5, 2, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xea, 0x3f}},  // shr rdx, 63
    {Form::ShiftCl, 7, 2, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xfa}},  // sar rdx, cl
    {Form::ShiftImm, 7, 2, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xfa}},  // sar rdx, 1
    {Form::ShiftImm, 7, 2, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xfa, 0x3f}},  // sar rdx, 63
    {Form::Set, 12, 3, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x9c, 0xc3}},  // setl bl
    {Form::MovImm32, 0, 3, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc3, 0xfb, 0xff, 0xff, 0xff}},  // mov rbx, -5
    {Form::MovImm32, 0, 3, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc3, 0xff, 0xff, 0xff, 0x7f}},  // mov rbx, 2147483647
    {Form::MovImmU32, 0, 3, 0, 255, 255, 1, 0, 2309737967, 5, {0xbb, 0xef, 0xcd, 0xab, 0x89}},  // mov ebx, 0x89abcdef
    {Form::MovImm64, 0, 3, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xbb, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rbx, 0x123456789abcdef0
    {Form::Neg, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xdb}},  // neg rbx
    {Form::Not, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd3}},  // not rbx
    {Form::Inc, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc3}},  // inc rbx
    {Form::Dec, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xcb}},  // dec rbx
    {Form::Idiv, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xfb}},  // idiv rbx
    {Form::Div, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf3}},  // div rbx
    {Form::ImulWide, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xeb}},  // imul rbx
    {Form::Div32, 0, 3, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf3}},  // div ebx
    {Form::Bswap, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xcb}},  // bswap rbx
    {Form::CallReg, 0, 3, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd3}},  // call rbx
    {Form::Push, 0, 3, 0, 255, 255, 1, 0, 0, 1, {0x53}},  // push rbx
    {Form::Pop, 0, 3, 0, 255, 255, 1, 0, 0, 1, {0x5b}},  // pop rbx
    {Form::TestImm, 0, 3, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc3, 0x34, 0x12, 0x00, 0x00}},  // test rbx, 0x1234
    {Form::AluImm, 0, 3, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc3, 0x05}},  // add rbx, 5
    {Form::AluImm, 0, 3, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc3, 0x80}},  // add rbx, -128
    {Form::AluImm, 7, 3, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xfb, 0x45, 0x23, 0x01, 0x00}},  // cmp rbx, 0x12345
    {Form::ImulImm, 0, 3, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xd9, 0x07}},  // imul rbx, rcx, 7
    {Form::ImulImm, 0, 1, 3, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xcb, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rbx, -0x12345
    {Form::ShiftCl, 0, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc3}},  // rol rbx, cl
    {Form::ShiftImm, 0, 3, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc3}},  // rol rbx, 1
    {Form::ShiftImm, 0, 3, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc3, 0x3f}},  // rol rbx, 63
    {Form::ShiftCl, 1, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xcb}},  // ror rbx, cl
    {Form::ShiftImm, 1, 3, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xcb}},  // ror rbx, 1
    {Form::ShiftImm, 1, 3, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xcb, 0x3f}},  // ror rbx, 63
    {Form::ShiftCl, 4, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe3}},  // shl rbx, cl
    {Form::ShiftImm, 4, 3, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe3}},  // shl rbx, 1
    {Form::ShiftImm, 4, 3, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe3, 0x3f}},  // shl rbx, 63
    {Form::ShiftCl, 5, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xeb}},  // shr rbx, cl
    {Form::ShiftImm, 5, 3, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xeb}},  // shr rbx, 1
    {Form::ShiftImm, 5, 3, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xeb, 0x3f}},  // shr rbx, 63
    {Form::ShiftCl, 7, 3, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xfb}},  // sar rbx, cl
    {Form::ShiftImm, 7, 3, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xfb}},  // sar rbx, 1
    {Form::ShiftImm, 7, 3, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xfb, 0x3f}},  // sar rbx, 63
    {Form::Set, 12, 4, 0, 255, 255, 1, 0, 0, 4, {0x40, 0x0f, 0x9c, 0xc4}},  // setl spl
    {Form::MovImm32, 0, 4, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc4, 0xfb, 0xff, 0xff, 0xff}},  // mov rsp, -5
    {Form::MovImm32, 0, 4, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc4, 0xff, 0xff, 0xff, 0x7f}},  // mov rsp, 2147483647
    {Form::MovImmU32, 0, 4, 0, 255, 255, 1, 0, 2309737967, 5, {0xbc, 0xef, 0xcd, 0xab, 0x89}},  // mov esp, 0x89abcdef
    {Form::MovImm64, 0, 4, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xbc, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rsp, 0x123456789abcdef0
    {Form::Neg, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xdc}},  // neg rsp
    {Form::Not, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd4}},  // not rsp
    {Form::Inc, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc4}},  // inc rsp
    {Form::Dec, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xcc}},  // dec rsp
    {Form::Idiv, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xfc}},  // idiv rsp
    {Form::Div, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf4}},  // div rsp
    {Form::ImulWide, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xec}},  // imul rsp
    {Form::Div32, 0, 4, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf4}},  // div esp
    {Form::Bswap, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xcc}},  // bswap rsp
    {Form::CallReg, 0, 4, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd4}},  // call rsp
    {Form::Push, 0, 4, 0, 255, 255, 1, 0, 0, 1, {0x54}},  // push rsp
    {Form::Pop, 0, 4, 0, 255, 255, 1, 0, 0, 1, {0x5c}},  // pop rsp
    {Form::TestImm, 0, 4, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc4, 0x34, 0x12, 0x00, 0x00}},  // test rsp, 0x1234
    {Form::AluImm, 0, 4, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc4, 0x05}},  // add rsp, 5
    {Form::AluImm, 0, 4, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc4, 0x80}},  // add rsp, -128
    {Form::AluImm, 7, 4, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xfc, 0x45, 0x23, 0x01, 0x00}},  // cmp rsp, 0x12345
    {Form::ImulImm, 0, 4, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xe1, 0x07}},  // imul rsp, rcx, 7
    {Form::ImulImm, 0, 1, 4, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xcc, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rsp, -0x12345
    {Form::ShiftCl, 0, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc4}},  // rol rsp, cl
    {Form::ShiftImm, 0, 4, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc4}},  // rol rsp, 1
    {Form::ShiftImm, 0, 4, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc4, 0x3f}},  // rol rsp, 63
    {Form::ShiftCl, 1, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xcc}},  // ror rsp, cl
    {Form::ShiftImm, 1, 4, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xcc}},  // ror rsp, 1
    {Form::ShiftImm, 1, 4, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xcc, 0x3f}},  // ror rsp, 63
    {Form::ShiftCl, 4, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe4}},  // shl rsp, cl
    {Form::ShiftImm, 4, 4, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe4}},  // shl rsp, 1
    {Form::ShiftImm, 4, 4, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe4, 0x3f}},  // shl rsp, 63
    {Form::ShiftCl, 5, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xec}},  // shr rsp, cl
    {Form::ShiftImm, 5, 4, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xec}},  // shr rsp, 1
    {Form::ShiftImm, 5, 4, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xec, 0x3f}},  // shr rsp, 63
    {Form::ShiftCl, 7, 4, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xfc}},  // sar rsp, cl
    {Form::ShiftImm, 7, 4, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xfc}},  // sar rsp, 1
    {Form::ShiftImm, 7, 4, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xfc, 0x3f}},  // sar rsp, 63
    {Form::Set, 12, 5, 0, 255, 255, 1, 0, 0, 4, {0x40, 0x0f, 0x9c, 0xc5}},  // setl bpl
    {Form::MovImm32, 0, 5, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc5, 0xfb, 0xff, 0xff, 0xff}},  // mov rbp, -5
    {Form::MovImm32, 0, 5, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc5, 0xff, 0xff, 0xff, 0x7f}},  // mov rbp, 2147483647
    {Form::MovImmU32, 0, 5, 0, 255, 255, 1, 0, 2309737967, 5, {0xbd, 0xef, 0xcd, 0xab, 0x89}},  // mov ebp, 0x89abcdef
    {Form::MovImm64, 0, 5, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xbd, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rbp, 0x123456789abcdef0
    {Form::Neg, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xdd}},  // neg rbp
    {Form::Not, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd5}},  // not rbp
    {Form::Inc, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc5}},  // inc rbp
    {Form::Dec, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xcd}},  // dec rbp
    {Form::Idiv, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xfd}},  // idiv rbp
    {Form::Div, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf5}},  // div rbp
    {Form::ImulWide, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xed}},  // imul rbp
    {Form::Div32, 0, 5, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf5}},  // div ebp
    {Form::Bswap, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xcd}},  // bswap rbp
    {Form::CallReg, 0, 5, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd5}},  // call rbp
    {Form::Push, 0, 5, 0, 255, 255, 1, 0, 0, 1, {0x55}},  // push rbp
    {Form::Pop, 0, 5, 0, 255, 255, 1, 0, 0, 1, {0x5d}},  // pop rbp
    {Form::TestImm, 0, 5, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc5, 0x34, 0x12, 0x00, 0x00}},  // test rbp, 0x1234
    {Form::AluImm, 0, 5, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc5, 0x05}},  // add rbp, 5
    {Form::AluImm, 0, 5, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc5, 0x80}},  // add rbp, -128
    {Form::AluImm, 7, 5, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xfd, 0x45, 0x23, 0x01, 0x00}},  // cmp rbp, 0x12345
    {Form::ImulImm, 0, 5, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xe9, 0x07}},  // imul rbp, rcx, 7
    {Form::ImulImm, 0, 1, 5, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xcd, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rbp, -0x12345
    {Form::ShiftCl, 0, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc5}},  // rol rbp, cl
    {Form::ShiftImm, 0, 5, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc5}},  // rol rbp, 1
    {Form::ShiftImm, 0, 5, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc5, 0x3f}},  // rol rbp, 63
    {Form::ShiftCl, 1, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xcd}},  // ror rbp, cl
    {Form::ShiftImm, 1, 5, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xcd}},  // ror rbp, 1
    {Form::ShiftImm, 1, 5, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xcd, 0x3f}},  // ror rbp, 63
    {Form::ShiftCl, 4, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe5}},  // shl rbp, cl
    {Form::ShiftImm, 4, 5, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe5}},  // shl rbp, 1
    {Form::ShiftImm, 4, 5, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe5, 0x3f}},  // shl rbp, 63
    {Form::ShiftCl, 5, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xed}},  // shr rbp, cl
    {Form::ShiftImm, 5, 5, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xed}},  // shr rbp, 1
    {Form::ShiftImm, 5, 5, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xed, 0x3f}},  // shr rbp, 63
    {Form::ShiftCl, 7, 5, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xfd}},  // sar rbp, cl
    {Form::ShiftImm, 7, 5, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xfd}},  // sar rbp, 1
    {Form::ShiftImm, 7, 5, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xfd, 0x3f}},  // sar rbp, 63
    {Form::Set, 12, 6, 0, 255, 255, 1, 0, 0, 4, {0x40, 0x0f, 0x9c, 0xc6}},  // setl sil
    {Form::MovImm32, 0, 6, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc6, 0xfb, 0xff, 0xff, 0xff}},  // mov rsi, -5
    {Form::MovImm32, 0, 6, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc6, 0xff, 0xff, 0xff, 0x7f}},  // mov rsi, 2147483647
    {Form::MovImmU32, 0, 6, 0, 255, 255, 1, 0, 2309737967, 5, {0xbe, 0xef, 0xcd, 0xab, 0x89}},  // mov esi, 0x89abcdef
    {Form::MovImm64, 0, 6, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xbe, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rsi, 0x123456789abcdef0
    {Form::Neg, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xde}},  // neg rsi
    {Form::Not, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd6}},  // not rsi
    {Form::Inc, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc6}},  // inc rsi
    {Form::Dec, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xce}},  // dec rsi
    {Form::Idiv, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xfe}},  // idiv rsi
    {Form::Div, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf6}},  // div rsi
    {Form::ImulWide, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xee}},  // imul rsi
    {Form::Div32, 0, 6, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf6}},  // div esi
    {Form::Bswap, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xce}},  // bswap rsi
    {Form::CallReg, 0, 6, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd6}},  // call rsi
    {Form::Push, 0, 6, 0, 255, 255, 1, 0, 0, 1, {0x56}},  // push rsi
    {Form::Pop, 0, 6, 0, 255, 255, 1, 0, 0, 1, {0x5e}},  // pop rsi
    {Form::TestImm, 0, 6, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc6, 0x34, 0x12, 0x00, 0x00}},  // test rsi, 0x1234
    {Form::AluImm, 0, 6, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc6, 0x05}},  // add rsi, 5
    {Form::AluImm, 0, 6, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc6, 0x80}},  // add rsi, -128
    {Form::AluImm, 7, 6, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xfe, 0x45, 0x23, 0x01, 0x00}},  // cmp rsi, 0x12345
    {Form::ImulImm, 0, 6, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xf1, 0x07}},  // imul rsi, rcx, 7
    {Form::ImulImm, 0, 1, 6, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xce, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rsi, -0x12345
    {Form::ShiftCl, 0, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc6}},  // rol rsi, cl
    {Form::ShiftImm, 0, 6, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc6}},  // rol rsi, 1
    {Form::ShiftImm, 0, 6, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc6, 0x3f}},  // rol rsi, 63
    {Form::ShiftCl, 1, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xce}},  // ror rsi, cl
    {Form::ShiftImm, 1, 6, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xce}},  // ror rsi, 1
    {Form::ShiftImm, 1, 6, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xce, 0x3f}},  // ror rsi, 63
    {Form::ShiftCl, 4, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe6}},  // shl rsi, cl
    {Form::ShiftImm, 4, 6, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe6}},  // shl rsi, 1
    {Form::ShiftImm, 4, 6, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe6, 0x3f}},  // shl rsi, 63
    {Form::ShiftCl, 5, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xee}},  // shr rsi, cl
    {Form::ShiftImm, 5, 6, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xee}},  // shr rsi, 1
    {Form::ShiftImm, 5, 6, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xee, 0x3f}},  // shr rsi, 63
    {Form::ShiftCl, 7, 6, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xfe}},  // sar rsi, cl
    {Form::ShiftImm, 7, 6, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xfe}},  // sar rsi, 1
    {Form::ShiftImm, 7, 6, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xfe, 0x3f}},  // sar rsi, 63
    {Form::Set, 12, 7, 0, 255, 255, 1, 0, 0, 4, {0x40, 0x0f, 0x9c, 0xc7}},  // setl dil
    {Form::MovImm32, 0, 7, 0, 255, 255, 1, 0, -5, 7, {0x48, 0xc7, 0xc7, 0xfb, 0xff, 0xff, 0xff}},  // mov rdi, -5
    {Form::MovImm32, 0, 7, 0, 255, 255, 1, 0, 2147483647, 7, {0x48, 0xc7, 0xc7, 0xff, 0xff, 0xff, 0x7f}},  // mov rdi, 2147483647
    {Form::MovImmU32, 0, 7, 0, 255, 255, 1, 0, 2309737967, 5, {0xbf, 0xef, 0xcd, 0xab, 0x89}},  // mov edi, 0x89abcdef
    {Form::MovImm64, 0, 7, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x48, 0xbf, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs rdi, 0x123456789abcdef0
    {Form::Neg, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xdf}},  // neg rdi
    {Form::Not, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xd7}},  // not rdi
    {Form::Inc, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xc7}},  // inc rdi
    {Form::Dec, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xff, 0xcf}},  // dec rdi
    {Form::Idiv, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xff}},  // idiv rdi
    {Form::Div, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xf7}},  // div rdi
    {Form::ImulWide, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xf7, 0xef}},  // imul rdi
    {Form::Div32, 0, 7, 0, 255, 255, 1, 0, 0, 2, {0xf7, 0xf7}},  // div edi
    {Form::Bswap, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0x0f, 0xcf}},  // bswap rdi
    {Form::CallReg, 0, 7, 0, 255, 255, 1, 0, 0, 2, {0xff, 0xd7}},  // call rdi
    {Form::Push, 0, 7, 0, 255, 255, 1, 0, 0, 1, {0x57}},  // push rdi
    {Form::Pop, 0, 7, 0, 255, 255, 1, 0, 0, 1, {0x5f}},  // pop rdi
    {Form::TestImm, 0, 7, 0, 255, 255, 1, 0, 4660, 7, {0x48, 0xf7, 0xc7, 0x34, 0x12, 0x00, 0x00}},  // test rdi, 0x1234
    {Form::AluImm, 0, 7, 0, 255, 255, 1, 0, 5, 4, {0x48, 0x83, 0xc7, 0x05}},  // add rdi, 5
    {Form::AluImm, 0, 7, 0, 255, 255, 1, 0, -128, 4, {0x48, 0x83, 0xc7, 0x80}},  // add rdi, -128
    {Form::AluImm, 7, 7, 0, 255, 255, 1, 0, 74565, 7, {0x48, 0x81, 0xff, 0x45, 0x23, 0x01, 0x00}},  // cmp rdi, 0x12345
    {Form::ImulImm, 0, 7, 1, 255, 255, 1, 0, 7, 4, {0x48, 0x6b, 0xf9, 0x07}},  // imul rdi, rcx, 7
    {Form::ImulImm, 0, 1, 7, 255, 255, 1, 0, -74565, 7, {0x48, 0x69, 0xcf, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, rdi, -0x12345
    {Form::ShiftCl, 0, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xc7}},  // rol rdi, cl
    {Form::ShiftImm, 0, 7, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xc7}},  // rol rdi, 1
    {Form::ShiftImm, 0, 7, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xc7, 0x3f}},  // rol rdi, 63
    {Form::ShiftCl, 1, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xcf}},  // ror rdi, cl
    {Form::ShiftImm, 1, 7, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xcf}},  // ror rdi, 1
    {Form::ShiftImm, 1, 7, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xcf, 0x3f}},  // ror rdi, 63
    {Form::ShiftCl, 4, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xe7}},  // shl rdi, cl
    {Form::ShiftImm, 4, 7, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xe7}},  // shl rdi, 1
    {Form::ShiftImm, 4, 7, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xe7, 0x3f}},  // shl rdi, 63
    {Form::ShiftCl, 5, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xef}},  // shr rdi, cl
    {Form::ShiftImm, 5, 7, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xef}},  // shr rdi, 1
    {Form::ShiftImm, 5, 7, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xef, 0x3f}},  // shr rdi, 63
    {Form::ShiftCl, 7, 7, 0, 255, 255, 1, 0, 0, 3, {0x48, 0xd3, 0xff}},  // sar rdi, cl
    {Form::ShiftImm, 7, 7, 0, 255, 255, 1, 0, 1, 3, {0x48, 0xd1, 0xff}},  // sar rdi, 1
    {Form::ShiftImm, 7, 7, 0, 255, 255, 1, 0, 63, 4, {0x48, 0xc1, 0xff, 0x3f}},  // sar rdi, 63
    {Form::Set, 12, 8, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc0}},  // setl r8b
    {Form::MovImm32, 0, 8, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc0, 0xfb, 0xff, 0xff, 0xff}},  // mov r8, -5
    {Form::MovImm32, 0, 8, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc0, 0xff, 0xff, 0xff, 0x7f}},  // mov r8, 2147483647
    {Form::MovImmU32, 0, 8, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xb8, 0xef, 0xcd, 0xab, 0x89}},  // mov r8d, 0x89abcdef
    {Form::MovImm64, 0, 8, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xb8, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r8, 0x123456789abcdef0
    {Form::Neg, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd8}},  // neg r8
    {Form::Not, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd0}},  // not r8
    {Form::Inc, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc0}},  // inc r8
    {Form::Dec, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc8}},  // dec r8
    {Form::Idiv, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf8}},  // idiv r8
    {Form::Div, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf0}},  // div r8
    {Form::ImulWide, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xe8}},  // imul r8
    {Form::Div32, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf0}},  // div r8d
    {Form::Bswap, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xc8}},  // bswap r8
    {Form::CallReg, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd0}},  // call r8
    {Form::Push, 0, 8, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x50}},  // push r8
    {Form::Pop, 0, 8, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x58}},  // pop r8
    {Form::TestImm, 0, 8, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc0, 0x34, 0x12, 0x00, 0x00}},  // test r8, 0x1234
    {Form::AluImm, 0, 8, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc0, 0x05}},  // add r8, 5
    {Form::AluImm, 0, 8, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc0, 0x80}},  // add r8, -128
    {Form::AluImm, 7, 8, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xf8, 0x45, 0x23, 0x01, 0x00}},  // cmp r8, 0x12345
    {Form::ImulImm, 0, 8, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xc1, 0x07}},  // imul r8, rcx, 7
    {Form::ImulImm, 0, 1, 8, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xc8, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r8, -0x12345
    {Form::ShiftCl, 0, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc0}},  // rol r8, cl
    {Form::ShiftImm, 0, 8, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc0}},  // rol r8, 1
    {Form::ShiftImm, 0, 8, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc0, 0x3f}},  // rol r8, 63
    {Form::ShiftCl, 1, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc8}},  // ror r8, cl
    {Form::ShiftImm, 1, 8, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc8}},  // ror r8, 1
    {Form::ShiftImm, 1, 8, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc8, 0x3f}},  // ror r8, 63
    {Form::ShiftCl, 4, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe0}},  // shl r8, cl
    {Form::ShiftImm, 4, 8, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe0}},  // shl r8, 1
    {Form::ShiftImm, 4, 8, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe0, 0x3f}},  // shl r8, 63
    {Form::ShiftCl, 5, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe8}},  // shr r8, cl
    {Form::ShiftImm, 5, 8, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe8}},  // shr r8, 1
    {Form::ShiftImm, 5, 8, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe8, 0x3f}},  // shr r8, 63
    {Form::ShiftCl, 7, 8, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xf8}},  // sar r8, cl
    {Form::ShiftImm, 7, 8, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xf8}},  // sar r8, 1
    {Form::ShiftImm, 7, 8, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xf8, 0x3f}},  // sar r8, 63
    {Form::Set, 12, 9, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc1}},  // setl r9b
    {Form::MovImm32, 0, 9, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc1, 0xfb, 0xff, 0xff, 0xff}},  // mov r9, -5
    {Form::MovImm32, 0, 9, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc1, 0xff, 0xff, 0xff, 0x7f}},  // mov r9, 2147483647
    {Form::MovImmU32, 0, 9, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xb9, 0xef, 0xcd, 0xab, 0x89}},  // mov r9d, 0x89abcdef
    {Form::MovImm64, 0, 9, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xb9, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r9, 0x123456789abcdef0
    {Form::Neg, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd9}},  // neg r9
    {Form::Not, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd1}},  // not r9
    {Form::Inc, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc1}},  // inc r9
    {Form::Dec, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc9}},  // dec r9
    {Form::Idiv, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf9}},  // idiv r9
    {Form::Div, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf1}},  // div r9
    {Form::ImulWide, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xe9}},  // imul r9
    {Form::Div32, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf1}},  // div r9d
    {Form::Bswap, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xc9}},  // bswap r9
    {Form::CallReg, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd1}},  // call r9
    {Form::Push, 0, 9, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x51}},  // push r9
    {Form::Pop, 0, 9, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x59}},  // pop r9
    {Form::TestImm, 0, 9, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc1, 0x34, 0x12, 0x00, 0x00}},  // test r9, 0x1234
    {Form::AluImm, 0, 9, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc1, 0x05}},  // add r9, 5
    {Form::AluImm, 0, 9, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc1, 0x80}},  // add r9, -128
    {Form::AluImm, 7, 9, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xf9, 0x45, 0x23, 0x01, 0x00}},  // cmp r9, 0x12345
    {Form::ImulImm, 0, 9, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xc9, 0x07}},  // imul r9, rcx, 7
    {Form::ImulImm, 0, 1, 9, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xc9, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r9, -0x12345
    {Form::ShiftCl, 0, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc1}},  // rol r9, cl
    {Form::ShiftImm, 0, 9, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc1}},  // rol r9, 1
    {Form::ShiftImm, 0, 9, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc1, 0x3f}},  // rol r9, 63
    {Form::ShiftCl, 1, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc9}},  // ror r9, cl
    {Form::ShiftImm, 1, 9, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc9}},  // ror r9, 1
    {Form::ShiftImm, 1, 9, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc9, 0x3f}},  // ror r9, 63
    {Form::ShiftCl, 4, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe1}},  // shl r9, cl
    {Form::ShiftImm, 4, 9, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe1}},  // shl r9, 1
    {Form::ShiftImm, 4, 9, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe1, 0x3f}},  // shl r9, 63
    {Form::ShiftCl, 5, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe9}},  // shr r9, cl
    {Form::ShiftImm, 5, 9, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe9}},  // shr r9, 1
    {Form::ShiftImm, 5, 9, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe9, 0x3f}},  // shr r9, 63
    {Form::ShiftCl, 7, 9, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xf9}},  // sar r9, cl
    {Form::ShiftImm, 7, 9, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xf9}},  // sar r9, 1
    {Form::ShiftImm, 7, 9, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xf9, 0x3f}},  // sar r9, 63
    {Form::Set, 12, 10, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc2}},  // setl r10b
    {Form::MovImm32, 0, 10, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc2, 0xfb, 0xff, 0xff, 0xff}},  // mov r10, -5
    {Form::MovImm32, 0, 10, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc2, 0xff, 0xff, 0xff, 0x7f}},  // mov r10, 2147483647
    {Form::MovImmU32, 0, 10, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xba, 0xef, 0xcd, 0xab, 0x89}},  // mov r10d, 0x89abcdef
    {Form::MovImm64, 0, 10, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xba, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r10, 0x123456789abcdef0
    {Form::Neg, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xda}},  // neg r10
    {Form::Not, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd2}},  // not r10
    {Form::Inc, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc2}},  // inc r10
    {Form::Dec, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xca}},  // dec r10
    {Form::Idiv, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xfa}},  // idiv r10
    {Form::Div, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf2}},  // div r10
    {Form::ImulWide, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xea}},  // imul r10
    {Form::Div32, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf2}},  // div r10d
    {Form::Bswap, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xca}},  // bswap r10
    {Form::CallReg, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd2}},  // call r10
    {Form::Push, 0, 10, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x52}},  // push r10
    {Form::Pop, 0, 10, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5a}},  // pop r10
    {Form::TestImm, 0, 10, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc2, 0x34, 0x12, 0x00, 0x00}},  // test r10, 0x1234
    {Form::AluImm, 0, 10, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc2, 0x05}},  // add r10, 5
    {Form::AluImm, 0, 10, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc2, 0x80}},  // add r10, -128
    {Form::AluImm, 7, 10, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xfa, 0x45, 0x23, 0x01, 0x00}},  // cmp r10, 0x12345
    {Form::ImulImm, 0, 10, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xd1, 0x07}},  // imul r10, rcx, 7
    {Form::ImulImm, 0, 1, 10, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xca, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r10, -0x12345
    {Form::ShiftCl, 0, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc2}},  // rol r10, cl
    {Form::ShiftImm, 0, 10, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc2}},  // rol r10, 1
    {Form::ShiftImm, 0, 10, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc2, 0x3f}},  // rol r10, 63
    {Form::ShiftCl, 1, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xca}},  // ror r10, cl
    {Form::ShiftImm, 1, 10, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xca}},  // ror r10, 1
    {Form::ShiftImm, 1, 10, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xca, 0x3f}},  // ror r10, 63
    {Form::ShiftCl, 4, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe2}},  // shl r10, cl
    {Form::ShiftImm, 4, 10, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe2}},  // shl r10, 1
    {Form::ShiftImm, 4, 10, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe2, 0x3f}},  // shl r10, 63
    {Form::ShiftCl, 5, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xea}},  // shr r10, cl
    {Form::ShiftImm, 5, 10, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xea}},  // shr r10, 1
    {Form::ShiftImm, 5, 10, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xea, 0x3f}},  // shr r10, 63
    {Form::ShiftCl, 7, 10, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xfa}},  // sar r10, cl
    {Form::ShiftImm, 7, 10, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xfa}},  // sar r10, 1
    {Form::ShiftImm, 7, 10, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xfa, 0x3f}},  // sar r10, 63
    {Form::Set, 12, 11, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc3}},  // setl r11b
    {Form::MovImm32, 0, 11, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc3, 0xfb, 0xff, 0xff, 0xff}},  // mov r11, -5
    {Form::MovImm32, 0, 11, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc3, 0xff, 0xff, 0xff, 0x7f}},  // mov r11, 2147483647
    {Form::MovImmU32, 0, 11, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xbb, 0xef, 0xcd, 0xab, 0x89}},  // mov r11d, 0x89abcdef
    {Form::MovImm64, 0, 11, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xbb, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r11, 0x123456789abcdef0
    {Form::Neg, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xdb}},  // neg r11
    {Form::Not, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd3}},  // not r11
    {Form::Inc, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc3}},  // inc r11
    {Form::Dec, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xcb}},  // dec r11
    {Form::Idiv, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xfb}},  // idiv r11
    {Form::Div, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf3}},  // div r11
    {Form::ImulWide, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xeb}},  // imul r11
    {Form::Div32, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf3}},  // div r11d
    {Form::Bswap, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xcb}},  // bswap r11
    {Form::CallReg, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd3}},  // call r11
    {Form::Push, 0, 11, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x53}},  // push r11
    {Form::Pop, 0, 11, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5b}},  // pop r11
    {Form::TestImm, 0, 11, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc3, 0x34, 0x12, 0x00, 0x00}},  // test r11, 0x1234
    {Form::AluImm, 0, 11, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc3, 0x05}},  // add r11, 5
    {Form::AluImm, 0, 11, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc3, 0x80}},  // add r11, -128
    {Form::AluImm, 7, 11, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xfb, 0x45, 0x23, 0x01, 0x00}},  // cmp r11, 0x12345
    {Form::ImulImm, 0, 11, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xd9, 0x07}},  // imul r11, rcx, 7
    {Form::ImulImm, 0, 1, 11, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xcb, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r11, -0x12345
    {Form::ShiftCl, 0, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc3}},  // rol r11, cl
    {Form::ShiftImm, 0, 11, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc3}},  // rol r11, 1
    {Form::ShiftImm, 0, 11, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc3, 0x3f}},  // rol r11, 63
    {Form::ShiftCl, 1, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xcb}},  // ror r11, cl
    {Form::ShiftImm, 1, 11, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xcb}},  // ror r11, 1
    {Form::ShiftImm, 1, 11, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xcb, 0x3f}},  // ror r11, 63
    {Form::ShiftCl, 4, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe3}},  // shl r11, cl
    {Form::ShiftImm, 4, 11, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe3}},  // shl r11, 1
    {Form::ShiftImm, 4, 11, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe3, 0x3f}},  // shl r11, 63
    {Form::ShiftCl, 5, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xeb}},  // shr r11, cl
    {Form::ShiftImm, 5, 11, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xeb}},  // shr r11, 1
    {Form::ShiftImm, 5, 11, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xeb, 0x3f}},  // shr r11, 63
    {Form::ShiftCl, 7, 11, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xfb}},  // sar r11, cl
    {Form::ShiftImm, 7, 11, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xfb}},  // sar r11, 1
    {Form::ShiftImm, 7, 11, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xfb, 0x3f}},  // sar r11, 63
    {Form::Set, 12, 12, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc4}},  // setl r12b
    {Form::MovImm32, 0, 12, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc4, 0xfb, 0xff, 0xff, 0xff}},  // mov r12, -5
    {Form::MovImm32, 0, 12, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc4, 0xff, 0xff, 0xff, 0x7f}},  // mov r12, 2147483647
    {Form::MovImmU32, 0, 12, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xbc, 0xef, 0xcd, 0xab, 0x89}},  // mov r12d, 0x89abcdef
    {Form::MovImm64, 0, 12, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xbc, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r12, 0x123456789abcdef0
    {Form::Neg, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xdc}},  // neg r12
    {Form::Not, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd4}},  // not r12
    {Form::Inc, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc4}},  // inc r12
    {Form::Dec, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xcc}},  // dec r12
    {Form::Idiv, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xfc}},  // idiv r12
    {Form::Div, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf4}},  // div r12
    {Form::ImulWide, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xec}},  // imul r12
    {Form::Div32, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf4}},  // div r12d
    {Form::Bswap, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xcc}},  // bswap r12
    {Form::CallReg, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd4}},  // call r12
    {Form::Push, 0, 12, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x54}},  // push r12
    {Form::Pop, 0, 12, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5c}},  // pop r12
    {Form::TestImm, 0, 12, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc4, 0x34, 0x12, 0x00, 0x00}},  // test r12, 0x1234
    {Form::AluImm, 0, 12, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc4, 0x05}},  // add r12, 5
    {Form::AluImm, 0, 12, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc4, 0x80}},  // add r12, -128
    {Form::AluImm, 7, 12, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xfc, 0x45, 0x23, 0x01, 0x00}},  // cmp r12, 0x12345
    {Form::ImulImm, 0, 12, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xe1, 0x07}},  // imul r12, rcx, 7
    {Form::ImulImm, 0, 1, 12, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xcc, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r12, -0x12345
    {Form::ShiftCl, 0, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc4}},  // rol r12, cl
    {Form::ShiftImm, 0, 12, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc4}},  // rol r12, 1
    {Form::ShiftImm, 0, 12, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc4, 0x3f}},  // rol r12, 63
    {Form::ShiftCl, 1, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xcc}},  // ror r12, cl
    {Form::ShiftImm, 1, 12, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xcc}},  // ror r12, 1
    {Form::ShiftImm, 1, 12, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xcc, 0x3f}},  // ror r12, 63
    {Form::ShiftCl, 4, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe4}},  // shl r12, cl
    {Form::ShiftImm, 4, 12, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe4}},  // shl r12, 1
    {Form::ShiftImm, 4, 12, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe4, 0x3f}},  // shl r12, 63
    {Form::ShiftCl, 5, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xec}},  // shr r12, cl
    {Form::ShiftImm, 5, 12, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xec}},  // shr r12, 1
    {Form::ShiftImm, 5, 12, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xec, 0x3f}},  // shr r12, 63
    {Form::ShiftCl, 7, 12, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xfc}},  // sar r12, cl
    {Form::ShiftImm, 7, 12, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xfc}},  // sar r12, 1
    {Form::ShiftImm, 7, 12, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xfc, 0x3f}},  // sar r12, 63
    {Form::Set, 12, 13, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc5}},  // setl r13b
    {Form::MovImm32, 0, 13, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc5, 0xfb, 0xff, 0xff, 0xff}},  // mov r13, -5
    {Form::MovImm32, 0, 13, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc5, 0xff, 0xff, 0xff, 0x7f}},  // mov r13, 2147483647
    {Form::MovImmU32, 0, 13, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xbd, 0xef, 0xcd, 0xab, 0x89}},  // mov r13d, 0x89abcdef
    {Form::MovImm64, 0, 13, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xbd, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r13, 0x123456789abcdef0
    {Form::Neg, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xdd}},  // neg r13
    {Form::Not, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd5}},  // not r13
    {Form::Inc, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc5}},  // inc r13
    {Form::Dec, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xcd}},  // dec r13
    {Form::Idiv, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xfd}},  // idiv r13
    {Form::Div, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf5}},  // div r13
    {Form::ImulWide, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xed}},  // imul r13
    {Form::Div32, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf5}},  // div r13d
    {Form::Bswap, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xcd}},  // bswap r13
    {Form::CallReg, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd5}},  // call r13
    {Form::Push, 0, 13, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x55}},  // push r13
    {Form::Pop, 0, 13, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5d}},  // pop r13
    {Form::TestImm, 0, 13, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc5, 0x34, 0x12, 0x00, 0x00}},  // test r13, 0x1234
    {Form::AluImm, 0, 13, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc5, 0x05}},  // add r13, 5
    {Form::AluImm, 0, 13, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc5, 0x80}},  // add r13, -128
    {Form::AluImm, 7, 13, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xfd, 0x45, 0x23, 0x01, 0x00}},  // cmp r13, 0x12345
    {Form::ImulImm, 0, 13, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xe9, 0x07}},  // imul r13, rcx, 7
    {Form::ImulImm, 0, 1, 13, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xcd, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r13, -0x12345
    {Form::ShiftCl, 0, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc5}},  // rol r13, cl
    {Form::ShiftImm, 0, 13, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc5}},  // rol r13, 1
    {Form::ShiftImm, 0, 13, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc5, 0x3f}},  // rol r13, 63
    {Form::ShiftCl, 1, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xcd}},  // ror r13, cl
    {Form::ShiftImm, 1, 13, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xcd}},  // ror r13, 1
    {Form::ShiftImm, 1, 13, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xcd, 0x3f}},  // ror r13, 63
    {Form::ShiftCl, 4, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe5}},  // shl r13, cl
    {Form::ShiftImm, 4, 13, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe5}},  // shl r13, 1
    {Form::ShiftImm, 4, 13, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe5, 0x3f}},  // shl r13, 63
    {Form::ShiftCl, 5, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xed}},  // shr r13, cl
    {Form::ShiftImm, 5, 13, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xed}},  // shr r13, 1
    {Form::ShiftImm, 5, 13, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xed, 0x3f}},  // shr r13, 63
    {Form::ShiftCl, 7, 13, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xfd}},  // sar r13, cl
    {Form::ShiftImm, 7, 13, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xfd}},  // sar r13, 1
    {Form::ShiftImm, 7, 13, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xfd, 0x3f}},  // sar r13, 63
    {Form::Set, 12, 14, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc6}},  // setl r14b
    {Form::MovImm32, 0, 14, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc6, 0xfb, 0xff, 0xff, 0xff}},  // mov r14, -5
    {Form::MovImm32, 0, 14, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc6, 0xff, 0xff, 0xff, 0x7f}},  // mov r14, 2147483647
    {Form::MovImmU32, 0, 14, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xbe, 0xef, 0xcd, 0xab, 0x89}},  // mov r14d, 0x89abcdef
    {Form::MovImm64, 0, 14, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xbe, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r14, 0x123456789abcdef0
    {Form::Neg, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xde}},  // neg r14
    {Form::Not, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd6}},  // not r14
    {Form::Inc, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc6}},  // inc r14
    {Form::Dec, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xce}},  // dec r14
    {Form::Idiv, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xfe}},  // idiv r14
    {Form::Div, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf6}},  // div r14
    {Form::ImulWide, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xee}},  // imul r14
    {Form::Div32, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf6}},  // div r14d
    {Form::Bswap, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xce}},  // bswap r14
    {Form::CallReg, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd6}},  // call r14
    {Form::Push, 0, 14, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x56}},  // push r14
    {Form::Pop, 0, 14, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5e}},  // pop r14
    {Form::TestImm, 0, 14, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc6, 0x34, 0x12, 0x00, 0x00}},  // test r14, 0x1234
    {Form::AluImm, 0, 14, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc6, 0x05}},  // add r14, 5
    {Form::AluImm, 0, 14, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc6, 0x80}},  // add r14, -128
    {Form::AluImm, 7, 14, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xfe, 0x45, 0x23, 0x01, 0x00}},  // cmp r14, 0x12345
    {Form::ImulImm, 0, 14, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xf1, 0x07}},  // imul r14, rcx, 7
    {Form::ImulImm, 0, 1, 14, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xce, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r14, -0x12345
    {Form::ShiftCl, 0, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc6}},  // rol r14, cl
    {Form::ShiftImm, 0, 14, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc6}},  // rol r14, 1
    {Form::ShiftImm, 0, 14, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc6, 0x3f}},  // rol r14, 63
    {Form::ShiftCl, 1, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xce}},  // ror r14, cl
    {Form::ShiftImm, 1, 14, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xce}},  // ror r14, 1
    {Form::ShiftImm, 1, 14, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xce, 0x3f}},  // ror r14, 63
    {Form::ShiftCl, 4, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe6}},  // shl r14, cl
    {Form::ShiftImm, 4, 14, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe6}},  // shl r14, 1
    {Form::ShiftImm, 4, 14, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe6, 0x3f}},  // shl r14, 63
    {Form::ShiftCl, 5, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xee}},  // shr r14, cl
    {Form::ShiftImm, 5, 14, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xee}},  // shr r14, 1
    {Form::ShiftImm, 5, 14, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xee, 0x3f}},  // shr r14, 63
    {Form::ShiftCl, 7, 14, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xfe}},  // sar r14, cl
    {Form::ShiftImm, 7, 14, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xfe}},  // sar r14, 1
    {Form::ShiftImm, 7, 14, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xfe, 0x3f}},  // sar r14, 63
    {Form::Set, 12, 15, 0, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x9c, 0xc7}},  // setl r15b
    {Form::MovImm32, 0, 15, 0, 255, 255, 1, 0, -5, 7, {0x49, 0xc7, 0xc7, 0xfb, 0xff, 0xff, 0xff}},  // mov r15, -5
    {Form::MovImm32, 0, 15, 0, 255, 255, 1, 0, 2147483647, 7, {0x49, 0xc7, 0xc7, 0xff, 0xff, 0xff, 0x7f}},  // mov r15, 2147483647
    {Form::MovImmU32, 0, 15, 0, 255, 255, 1, 0, 2309737967, 6, {0x41, 0xbf, 0xef, 0xcd, 0xab, 0x89}},  // mov r15d, 0x89abcdef
    {Form::MovImm64, 0, 15, 0, 255, 255, 1, 0, 1311768467463790320, 10, {0x49, 0xbf, 0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12}},  // movabs r15, 0x123456789abcdef0
    {Form::Neg, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xdf}},  // neg r15
    {Form::Not, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xd7}},  // not r15
    {Form::Inc, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xc7}},  // inc r15
    {Form::Dec, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xff, 0xcf}},  // dec r15
    {Form::Idiv, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xff}},  // idiv r15
    {Form::Div, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xf7}},  // div r15
    {Form::ImulWide, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xf7, 0xef}},  // imul r15
    {Form::Div32, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xf7, 0xf7}},  // div r15d
    {Form::Bswap, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0x0f, 0xcf}},  // bswap r15
    {Form::CallReg, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x41, 0xff, 0xd7}},  // call r15
    {Form::Push, 0, 15, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x57}},  // push r15
    {Form::Pop, 0, 15, 0, 255, 255, 1, 0, 0, 2, {0x41, 0x5f}},  // pop r15
    {Form::TestImm, 0, 15, 0, 255, 255, 1, 0, 4660, 7, {0x49, 0xf7, 0xc7, 0x34, 0x12, 0x00, 0x00}},  // test r15, 0x1234
    {Form::AluImm, 0, 15, 0, 255, 255, 1, 0, 5, 4, {0x49, 0x83, 0xc7, 0x05}},  // add r15, 5
    {Form::AluImm, 0, 15, 0, 255, 255, 1, 0, -128, 4, {0x49, 0x83, 0xc7, 0x80}},  // add r15, -128
    {Form::AluImm, 7, 15, 0, 255, 255, 1, 0, 74565, 7, {0x49, 0x81, 0xff, 0x45, 0x23, 0x01, 0x00}},  // cmp r15, 0x12345
    {Form::ImulImm, 0, 15, 1, 255, 255, 1, 0, 7, 4, {0x4c, 0x6b, 0xf9, 0x07}},  // imul r15, rcx, 7
    {Form::ImulImm, 0, 1, 15, 255, 255, 1, 0, -74565, 7, {0x49, 0x69, 0xcf, 0xbb, 0xdc, 0xfe, 0xff}},  // imul rcx, r15, -0x12345
    {Form::ShiftCl, 0, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xc7}},  // rol r15, cl
    {Form::ShiftImm, 0, 15, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xc7}},  // rol r15, 1
    {Form::ShiftImm, 0, 15, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xc7, 0x3f}},  // rol r15, 63
    {Form::ShiftCl, 1, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xcf}},  // ror r15, cl
    {Form::ShiftImm, 1, 15, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xcf}},  // ror r15, 1
    {Form::ShiftImm, 1, 15, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xcf, 0x3f}},  // ror r15, 63
    {Form::ShiftCl, 4, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xe7}},  // shl r15, cl
    {Form::ShiftImm, 4, 15, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xe7}},  // shl r15, 1
    {Form::ShiftImm, 4, 15, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xe7, 0x3f}},  // shl r15, 63
    {Form::ShiftCl, 5, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xef}},  // shr r15, cl
    {Form::ShiftImm, 5, 15, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xef}},  // shr r15, 1
    {Form::ShiftImm, 5, 15, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xef, 0x3f}},  // shr r15, 63
    {Form::ShiftCl, 7, 15, 0, 255, 255, 1, 0, 0, 3, {0x49, 0xd3, 0xff}},  // sar r15, cl
    {Form::ShiftImm, 7, 15, 0, 255, 255, 1, 0, 1, 3, {0x49, 0xd1, 0xff}},  // sar r15, 1
    {Form::ShiftImm, 7, 15, 0, 255, 255, 1, 0, 63, 4, {0x49, 0xc1, 0xff, 0x3f}},  // sar r15, 63
    {Form::AluImm, 0, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xc0, 0x64}},  // add rax, 100
    {Form::AluImm, 0, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x05, 0xe8, 0x03, 0x00, 0x00}},  // add rax, 1000
    {Form::AluImm, 0, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xc3, 0x64}},  // add rbx, 100
    {Form::AluImm, 0, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xc3, 0xe8, 0x03, 0x00, 0x00}},  // add rbx, 1000
    {Form::AluImm, 0, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xc1, 0x64}},  // add r9, 100
    {Form::AluImm, 0, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xc1, 0xe8, 0x03, 0x00, 0x00}},  // add r9, 1000
    {Form::AluImm, 0, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xc5, 0x64}},  // add r13, 100
    {Form::AluImm, 0, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xc5, 0xe8, 0x03, 0x00, 0x00}},  // add r13, 1000
    {Form::AluImm, 1, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xc8, 0x64}},  // or rax, 100
    {Form::AluImm, 1, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x0d, 0xe8, 0x03, 0x00, 0x00}},  // or rax, 1000
    {Form::AluImm, 1, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xcb, 0x64}},  // or rbx, 100
    {Form::AluImm, 1, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xcb, 0xe8, 0x03, 0x00, 0x00}},  // or rbx, 1000
    {Form::AluImm, 1, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xc9, 0x64}},  // or r9, 100
    {Form::AluImm, 1, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xc9, 0xe8, 0x03, 0x00, 0x00}},  // or r9, 1000
    {Form::AluImm, 1, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xcd, 0x64}},  // or r13, 100
    {Form::AluImm, 1, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xcd, 0xe8, 0x03, 0x00, 0x00}},  // or r13, 1000
    {Form::AluImm, 2, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xd0, 0x64}},  // adc rax, 100
    {Form::AluImm, 2, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x15, 0xe8, 0x03, 0x00, 0x00}},  // adc rax, 1000
    {Form::AluImm, 2, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xd3, 0x64}},  // adc rbx, 100
    {Form::AluImm, 2, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xd3, 0xe8, 0x03, 0x00, 0x00}},  // adc rbx, 1000
    {Form::AluImm, 2, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xd1, 0x64}},  // adc r9, 100
    {Form::AluImm, 2, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xd1, 0xe8, 0x03, 0x00, 0x00}},  // adc r9, 1000
    {Form::AluImm, 2, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xd5, 0x64}},  // adc r13, 100
    {Form::AluImm, 2, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xd5, 0xe8, 0x03, 0x00, 0x00}},  // adc r13, 1000
    {Form::AluImm, 3, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xd8, 0x64}},  // sbb rax, 100
    {Form::AluImm, 3, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x1d, 0xe8, 0x03, 0x00, 0x00}},  // sbb rax, 1000
    {Form::AluImm, 3, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xdb, 0x64}},  // sbb rbx, 100
    {Form::AluImm, 3, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xdb, 0xe8, 0x03, 0x00, 0x00}},  // sbb rbx, 1000
    {Form::AluImm, 3, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xd9, 0x64}},  // sbb r9, 100
    {Form::AluImm, 3, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xd9, 0xe8, 0x03, 0x00, 0x00}},  // sbb r9, 1000
    {Form::AluImm, 3, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xdd, 0x64}},  // sbb r13, 100
    {Form::AluImm, 3, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xdd, 0xe8, 0x03, 0x00, 0x00}},  // sbb r13, 1000
    {Form::AluImm, 4, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xe0, 0x64}},  // and rax, 100
    {Form::AluImm, 4, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x25, 0xe8, 0x03, 0x00, 0x00}},  // and rax, 1000
    {Form::AluImm, 4, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xe3, 0x64}},  // and rbx, 100
    {Form::AluImm, 4, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xe3, 0xe8, 0x03, 0x00, 0x00}},  // and rbx, 1000
    {Form::AluImm, 4, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xe1, 0x64}},  // and r9, 100
    {Form::AluImm, 4, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xe1, 0xe8, 0x03, 0x00, 0x00}},  // and r9, 1000
    {Form::AluImm, 4, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xe5, 0x64}},  // and r13, 100
    {Form::AluImm, 4, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xe5, 0xe8, 0x03, 0x00, 0x00}},  // and r13, 1000
    {Form::AluImm, 5, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xe8, 0x64}},  // sub rax, 100
    {Form::AluImm, 5, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x2d, 0xe8, 0x03, 0x00, 0x00}},  // sub rax, 1000
    {Form::AluImm, 5, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xeb, 0x64}},  // sub rbx, 100
    {Form::AluImm, 5, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xeb, 0xe8, 0x03, 0x00, 0x00}},  // sub rbx, 1000
    {Form::AluImm, 5, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xe9, 0x64}},  // sub r9, 100
    {Form::AluImm, 5, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xe9, 0xe8, 0x03, 0x00, 0x00}},  // sub r9, 1000
    {Form::AluImm, 5, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xed, 0x64}},  // sub r13, 100
    {Form::AluImm, 5, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xed, 0xe8, 0x03, 0x00, 0x00}},  // sub r13, 1000
    {Form::AluImm, 6, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xf0, 0x64}},  // xor rax, 100
    {Form::AluImm, 6, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x35, 0xe8, 0x03, 0x00, 0x00}},  // xor rax, 1000
    {Form::AluImm, 6, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xf3, 0x64}},  // xor rbx, 100
    {Form::AluImm, 6, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xf3, 0xe8, 0x03, 0x00, 0x00}},  // xor rbx, 1000
    {Form::AluImm, 6, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xf1, 0x64}},  // xor r9, 100
    {Form::AluImm, 6, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xf1, 0xe8, 0x03, 0x00, 0x00}},  // xor r9, 1000
    {Form::AluImm, 6, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xf5, 0x64}},  // xor r13, 100
    {Form::AluImm, 6, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xf5, 0xe8, 0x03, 0x00, 0x00}},  // xor r13, 1000
    {Form::AluImm, 7, 0, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xf8, 0x64}},  // cmp rax, 100
    {Form::AluImm, 7, 0, 0, 255, 255, 1, 0, 1000, 6, {0x48, 0x3d, 0xe8, 0x03, 0x00, 0x00}},  // cmp rax, 1000
    {Form::AluImm, 7, 3, 0, 255, 255, 1, 0, 100, 4, {0x48, 0x83, 0xfb, 0x64}},  // cmp rbx, 100
    {Form::AluImm, 7, 3, 0, 255, 255, 1, 0, 1000, 7, {0x48, 0x81, 0xfb, 0xe8, 0x03, 0x00, 0x00}},  // cmp rbx, 1000
    {Form::AluImm, 7, 9, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xf9, 0x64}},  // cmp r9, 100
    {Form::AluImm, 7, 9, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xf9, 0xe8, 0x03, 0x00, 0x00}},  // cmp r9, 1000
    {Form::AluImm, 7, 13, 0, 255, 255, 1, 0, 100, 4, {0x49, 0x83, 0xfd, 0x64}},  // cmp r13, 100
    {Form::AluImm, 7, 13, 0, 255, 255, 1, 0, 1000, 7, {0x49, 0x81, 0xfd, 0xe8, 0x03, 0x00, 0x00}},  // cmp r13, 1000
    {Form::Load, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x43, 0x08}},  // mov rax, qword ptr [rbx + 8]
    {Form::Load, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x4b, 0x08}},  // mov rcx, qword ptr [rbx + 8]
    {Form::Load, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x53, 0x08}},  // mov rdx, qword ptr [rbx + 8]
    {Form::Load, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x5b, 0x08}},  // mov rbx, qword ptr [rbx + 8]
    {Form::Load, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x63, 0x08}},  // mov rsp, qword ptr [rbx + 8]
    {Form::Load, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x6b, 0x08}},  // mov rbp, qword ptr [rbx + 8]
    {Form::Load, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x73, 0x08}},  // mov rsi, qword ptr [rbx + 8]
    {Form::Load, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x7b, 0x08}},  // mov rdi, qword ptr [rbx + 8]
    {Form::Load, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x43, 0x08}},  // mov r8, qword ptr [rbx + 8]
    {Form::Load, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x4b, 0x08}},  // mov r9, qword ptr [rbx + 8]
    {Form::Load, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x53, 0x08}},  // mov r10, qword ptr [rbx + 8]
    {Form::Load, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x5b, 0x08}},  // mov r11, qword ptr [rbx + 8]
    {Form::Load, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x63, 0x08}},  // mov r12, qword ptr [rbx + 8]
    {Form::Load, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x6b, 0x08}},  // mov r13, qword ptr [rbx + 8]
    {Form::Load, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x73, 0x08}},  // mov r14, qword ptr [rbx + 8]
    {Form::Load, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8b, 0x7b, 0x08}},  // mov r15, qword ptr [rbx + 8]
    {Form::Load, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x10}},  // mov rdx, qword ptr [rax]
    {Form::Load, 0, 2, 0, 0, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x50, 0x08}},  // mov rdx, qword ptr [rax + 8]
    {Form::Load, 0, 2, 0, 0, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x50, 0x80}},  // mov rdx, qword ptr [rax - 128]
    {Form::Load, 0, 2, 0, 0, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x90, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rax + 74565]
    {Form::Load, 0, 2, 0, 1, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x11}},  // mov rdx, qword ptr [rcx]
    {Form::Load, 0, 2, 0, 1, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x51, 0x08}},  // mov rdx, qword ptr [rcx + 8]
    {Form::Load, 0, 2, 0, 1, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x51, 0x80}},  // mov rdx, qword ptr [rcx - 128]
    {Form::Load, 0, 2, 0, 1, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x91, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rcx + 74565]
    {Form::Load, 0, 2, 0, 2, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x12}},  // mov rdx, qword ptr [rdx]
    {Form::Load, 0, 2, 0, 2, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x52, 0x08}},  // mov rdx, qword ptr [rdx + 8]
    {Form::Load, 0, 2, 0, 2, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x52, 0x80}},  // mov rdx, qword ptr [rdx - 128]
    {Form::Load, 0, 2, 0, 2, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x92, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rdx + 74565]
    {Form::Load, 0, 2, 0, 3, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x13}},  // mov rdx, qword ptr [rbx]
    {Form::Load, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x53, 0x08}},  // mov rdx, qword ptr [rbx + 8]
    {Form::Load, 0, 2, 0, 3, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x53, 0x80}},  // mov rdx, qword ptr [rbx - 128]
    {Form::Load, 0, 2, 0, 3, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x93, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rbx + 74565]
    {Form::Load, 0, 2, 0, 4, 255, 1, 0, 0, 4, {0x48, 0x8b, 0x14, 0x24}},  // mov rdx, qword ptr [rsp]
    {Form::Load, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x8b, 0x54, 0x24, 0x08}},  // mov rdx, qword ptr [rsp + 8]
    {Form::Load, 0, 2, 0, 4, 255, 1, -128, 0, 5, {0x48, 0x8b, 0x54, 0x24, 0x80}},  // mov rdx, qword ptr [rsp - 128]
    {Form::Load, 0, 2, 0, 4, 255, 1, 74565, 0, 8, {0x48, 0x8b, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rsp + 74565]
    {Form::Load, 0, 2, 0, 5, 255, 1, 0, 0, 4, {0x48, 0x8b, 0x55, 0x00}},  // mov rdx, qword ptr [rbp]
    {Form::Load, 0, 2, 0, 5, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x55, 0x08}},  // mov rdx, qword ptr [rbp + 8]
    {Form::Load, 0, 2, 0, 5, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x55, 0x80}},  // mov rdx, qword ptr [rbp - 128]
    {Form::Load, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rbp + 74565]
    {Form::Load, 0, 2, 0, 6, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x16}},  // mov rdx, qword ptr [rsi]
    {Form::Load, 0, 2, 0, 6, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x56, 0x08}},  // mov rdx, qword ptr [rsi + 8]
    {Form::Load, 0, 2, 0, 6, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x56, 0x80}},  // mov rdx, qword ptr [rsi - 128]
    {Form::Load, 0, 2, 0, 6, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x96, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rsi + 74565]
    {Form::Load, 0, 2, 0, 7, 255, 1, 0, 0, 3, {0x48, 0x8b, 0x17}},  // mov rdx, qword ptr [rdi]
    {Form::Load, 0, 2, 0, 7, 255, 1, 8, 0, 4, {0x48, 0x8b, 0x57, 0x08}},  // mov rdx, qword ptr [rdi + 8]
    {Form::Load, 0, 2, 0, 7, 255, 1, -128, 0, 4, {0x48, 0x8b, 0x57, 0x80}},  // mov rdx, qword ptr [rdi - 128]
    {Form::Load, 0, 2, 0, 7, 255, 1, 74565, 0, 7, {0x48, 0x8b, 0x97, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [rdi + 74565]
    {Form::Load, 0, 2, 0, 8, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x10}},  // mov rdx, qword ptr [r8]
    {Form::Load, 0, 2, 0, 8, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x50, 0x08}},  // mov rdx, qword ptr [r8 + 8]
    {Form::Load, 0, 2, 0, 8, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x50, 0x80}},  // mov rdx, qword ptr [r8 - 128]
    {Form::Load, 0, 2, 0, 8, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x90, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r8 + 74565]
    {Form::Load, 0, 2, 0, 9, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x11}},  // mov rdx, qword ptr [r9]
    {Form::Load, 0, 2, 0, 9, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x51, 0x08}},  // mov rdx, qword ptr [r9 + 8]
    {Form::Load, 0, 2, 0, 9, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x51, 0x80}},  // mov rdx, qword ptr [r9 - 128]
    {Form::Load, 0, 2, 0, 9, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x91, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r9 + 74565]
    {Form::Load, 0, 2, 0, 10, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x12}},  // mov rdx, qword ptr [r10]
    {Form::Load, 0, 2, 0, 10, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x52, 0x08}},  // mov rdx, qword ptr [r10 + 8]
    {Form::Load, 0, 2, 0, 10, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x52, 0x80}},  // mov rdx, qword ptr [r10 - 128]
    {Form::Load, 0, 2, 0, 10, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x92, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r10 + 74565]
    {Form::Load, 0, 2, 0, 11, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x13}},  // mov rdx, qword ptr [r11]
    {Form::Load, 0, 2, 0, 11, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x53, 0x08}},  // mov rdx, qword ptr [r11 + 8]
    {Form::Load, 0, 2, 0, 11, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x53, 0x80}},  // mov rdx, qword ptr [r11 - 128]
    {Form::Load, 0, 2, 0, 11, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x93, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r11 + 74565]
    {Form::Load, 0, 2, 0, 12, 255, 1, 0, 0, 4, {0x49, 0x8b, 0x14, 0x24}},  // mov rdx, qword ptr [r12]
    {Form::Load, 0, 2, 0, 12, 255, 1, 8, 0, 5, {0x49, 0x8b, 0x54, 0x24, 0x08}},  // mov rdx, qword ptr [r12 + 8]
    {Form::Load, 0, 2, 0, 12, 255, 1, -128, 0, 5, {0x49, 0x8b, 0x54, 0x24, 0x80}},  // mov rdx, qword ptr [r12 - 128]
    {Form::Load, 0, 2, 0, 12, 255, 1, 74565, 0, 8, {0x49, 0x8b, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r12 + 74565]
    {Form::Load, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x8b, 0x55, 0x00}},  // mov rdx, qword ptr [r13]
    {Form::Load, 0, 2, 0, 13, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x55, 0x08}},  // mov rdx, qword ptr [r13 + 8]
    {Form::Load, 0, 2, 0, 13, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x55, 0x80}},  // mov rdx, qword ptr [r13 - 128]
    {Form::Load, 0, 2, 0, 13, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r13 + 74565]
    {Form::Load, 0, 2, 0, 14, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x16}},  // mov rdx, qword ptr [r14]
    {Form::Load, 0, 2, 0, 14, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x56, 0x08}},  // mov rdx, qword ptr [r14 + 8]
    {Form::Load, 0, 2, 0, 14, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x56, 0x80}},  // mov rdx, qword ptr [r14 - 128]
    {Form::Load, 0, 2, 0, 14, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x96, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r14 + 74565]
    {Form::Load, 0, 2, 0, 15, 255, 1, 0, 0, 3, {0x49, 0x8b, 0x17}},  // mov rdx, qword ptr [r15]
    {Form::Load, 0, 2, 0, 15, 255, 1, 8, 0, 4, {0x49, 0x8b, 0x57, 0x08}},  // mov rdx, qword ptr [r15 + 8]
    {Form::Load, 0, 2, 0, 15, 255, 1, -128, 0, 4, {0x49, 0x8b, 0x57, 0x80}},  // mov rdx, qword ptr [r15 - 128]
    {Form::Load, 0, 2, 0, 15, 255, 1, 74565, 0, 7, {0x49, 0x8b, 0x97, 0x45, 0x23, 0x01, 0x00}},  // mov rdx, qword ptr [r15 + 74565]
    {Form::Load, 0, 2, 0, 0, 0, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xc0, 0x10}},  // mov rdx, qword ptr [rax + rax*8 + 16]
    {Form::Load, 0, 2, 0, 0, 1, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xc8, 0x10}},  // mov rdx, qword ptr [rax + rcx*8 + 16]
    {Form::Load, 0, 2, 0, 0, 2, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xd0, 0x10}},  // mov rdx, qword ptr [rax + rdx*8 + 16]
    {Form::Load, 0, 2, 0, 0, 3, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xd8, 0x10}},  // mov rdx, qword ptr [rax + rbx*8 + 16]
    {Form::Load, 0, 2, 0, 0, 5, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xe8, 0x10}},  // mov rdx, qword ptr [rax + rbp*8 + 16]
    {Form::Load, 0, 2, 0, 0, 6, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xf0, 0x10}},  // mov rdx, qword ptr [rax + rsi*8 + 16]
    {Form::Load, 0, 2, 0, 0, 7, 8, 16, 0, 5, {0x48, 0x8b, 0x54, 0xf8, 0x10}},  // mov rdx, qword ptr [rax + rdi*8 + 16]
    {Form::Load, 0, 2, 0, 0, 8, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xc0, 0x10}},  // mov rdx, qword ptr [rax + r8*8 + 16]
    {Form::Load, 0, 2, 0, 0, 9, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xc8, 0x10}},  // mov rdx, qword ptr [rax + r9*8 + 16]
    {Form::Load, 0, 2, 0, 0, 10, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xd0, 0x10}},  // mov rdx, qword ptr [rax + r10*8 + 16]
    {Form::Load, 0, 2, 0, 0, 11, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xd8, 0x10}},  // mov rdx, qword ptr [rax + r11*8 + 16]
    {Form::Load, 0, 2, 0, 0, 12, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xe0, 0x10}},  // mov rdx, qword ptr [rax + r12*8 + 16]
    {Form::Load, 0, 2, 0, 0, 13, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xe8, 0x10}},  // mov rdx, qword ptr [rax + r13*8 + 16]
    {Form::Load, 0, 2, 0, 0, 14, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xf0, 0x10}},  // mov rdx, qword ptr [rax + r14*8 + 16]
    {Form::Load, 0, 2, 0, 0, 15, 8, 16, 0, 5, {0x4a, 0x8b, 0x54, 0xf8, 0x10}},  // mov rdx, qword ptr [rax + r15*8 + 16]
    {Form::Load, 0, 2, 0, 12, 13, 1, -8, 0, 5, {0x4b, 0x8b, 0x54, 0x2c, 0xf8}},  // mov rdx, qword ptr [r12 + r13*1 - 8]
    {Form::Load, 0, 2, 0, 12, 13, 2, -8, 0, 5, {0x4b, 0x8b, 0x54, 0x6c, 0xf8}},  // mov rdx, qword ptr [r12 + r13*2 - 8]
    {Form::Load, 0, 2, 0, 12, 13, 4, -8, 0, 5, {0x4b, 0x8b, 0x54, 0xac, 0xf8}},  // mov rdx, qword ptr [r12 + r13*4 - 8]
    {Form::Load, 0, 2, 0, 12, 13, 8, -8, 0, 5, {0x4b, 0x8b, 0x54, 0xec, 0xf8}},  // mov rdx, qword ptr [r12 + r13*8 - 8]
    {Form::Load, 0, 2, 0, 4, 0, 1, 0, 0, 4, {0x48, 0x8b, 0x14, 0x04}},  // mov rdx, qword ptr [rsp + rax*1]
    {Form::Load, 0, 2, 0, 5, 9, 4, 0, 0, 5, {0x4a, 0x8b, 0x54, 0x8d, 0x00}},  // mov rdx, qword ptr [rbp + r9*4]
    {Form::Load, 0, 2, 0, 13, 15, 8, 305419896, 0, 8, {0x4b, 0x8b, 0x94, 0xfd, 0x78, 0x56, 0x34, 0x12}},  // mov rdx, qword ptr [r13 + r15*8 + 305419896]
    {Form::Load, 0, 2, 0, 4, 12, 2, 127, 0, 5, {0x4a, 0x8b, 0x54, 0x64, 0x7f}},  // mov rdx, qword ptr [rsp + r12*2 + 127]
    {Form::Load, 0, 2, 0, 12, 5, 1, 128, 0, 8, {0x49, 0x8b, 0x94, 0x2c, 0x80, 0x00, 0x00, 0x00}},  // mov rdx, qword ptr [r12 + rbp*1 + 128]
    {Form::Load, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x8b, 0x08}},  // mov r9, qword ptr [rax]
    {Form::Load, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x8b, 0x4c, 0x24, 0x08}},  // mov r9, qword ptr [rsp + 8]
    {Form::Load, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x8b, 0x4d, 0x00}},  // mov r9, qword ptr [r13]
    {Form::Load, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x8b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov r9, qword ptr [r12 + r9*8 - 4096]
    {Form::Load, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x8b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov r9, qword ptr [rbp + 74565]
    {Form::Load32, 0, 0, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x43, 0x08}},  // mov eax, dword ptr [rbx + 8]
    {Form::Load32, 0, 1, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x4b, 0x08}},  // mov ecx, dword ptr [rbx + 8]
    {Form::Load32, 0, 2, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x53, 0x08}},  // mov edx, dword ptr [rbx + 8]
    {Form::Load32, 0, 3, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x5b, 0x08}},  // mov ebx, dword ptr [rbx + 8]
    {Form::Load32, 0, 4, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x63, 0x08}},  // mov esp, dword ptr [rbx + 8]
    {Form::Load32, 0, 5, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x6b, 0x08}},  // mov ebp, dword ptr [rbx + 8]
    {Form::Load32, 0, 6, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x73, 0x08}},  // mov esi, dword ptr [rbx + 8]
    {Form::Load32, 0, 7, 0, 3, 255, 1, 8, 0, 3, {0x8b, 0x7b, 0x08}},  // mov edi, dword ptr [rbx + 8]
    {Form::Load32, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x43, 0x08}},  // mov r8d, dword ptr [rbx + 8]
    {Form::Load32, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x4b, 0x08}},  // mov r9d, dword ptr [rbx + 8]
    {Form::Load32, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x53, 0x08}},  // mov r10d, dword ptr [rbx + 8]
    {Form::Load32, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x5b, 0x08}},  // mov r11d, dword ptr [rbx + 8]
    {Form::Load32, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x63, 0x08}},  // mov r12d, dword ptr [rbx + 8]
    {Form::Load32, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x6b, 0x08}},  // mov r13d, dword ptr [rbx + 8]
    {Form::Load32, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x73, 0x08}},  // mov r14d, dword ptr [rbx + 8]
    {Form::Load32, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x8b, 0x7b, 0x08}},  // mov r15d, dword ptr [rbx + 8]
    {Form::Load32, 0, 2, 0, 0, 255, 1, 0, 0, 2, {0x8b, 0x10}},  // mov edx, dword ptr [rax]
    {Form::Load32, 0, 2, 0, 4, 255, 1, 8, 0, 4, {0x8b, 0x54, 0x24, 0x08}},  // mov edx, dword ptr [rsp + 8]
    {Form::Load32, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x41, 0x8b, 0x55, 0x00}},  // mov edx, dword ptr [r13]
    {Form::Load32, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x43, 0x8b, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov edx, dword ptr [r12 + r9*8 - 4096]
    {Form::Load32, 0, 2, 0, 5, 255, 1, 74565, 0, 6, {0x8b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov edx, dword ptr [rbp + 74565]
    {Form::Load32, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x44, 0x8b, 0x08}},  // mov r9d, dword ptr [rax]
    {Form::Load32, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x44, 0x8b, 0x4c, 0x24, 0x08}},  // mov r9d, dword ptr [rsp + 8]
    {Form::Load32, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x45, 0x8b, 0x4d, 0x00}},  // mov r9d, dword ptr [r13]
    {Form::Load32, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x47, 0x8b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov r9d, dword ptr [r12 + r9*8 - 4096]
    {Form::Load32, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x44, 0x8b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov r9d, dword ptr [rbp + 74565]
    {Form::LoadByte, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x43, 0x08}},  // movzx eax, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x4b, 0x08}},  // movzx ecx, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x53, 0x08}},  // movzx edx, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x5b, 0x08}},  // movzx ebx, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x63, 0x08}},  // movzx esp, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x6b, 0x08}},  // movzx ebp, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x73, 0x08}},  // movzx esi, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb6, 0x7b, 0x08}},  // movzx edi, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x43, 0x08}},  // movzx r8d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x4b, 0x08}},  // movzx r9d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x53, 0x08}},  // movzx r10d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x5b, 0x08}},  // movzx r11d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x63, 0x08}},  // movzx r12d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x6b, 0x08}},  // movzx r13d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x73, 0x08}},  // movzx r14d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb6, 0x7b, 0x08}},  // movzx r15d, byte ptr [rbx + 8]
    {Form::LoadByte, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0xb6, 0x10}},  // movzx edx, byte ptr [rax]
    {Form::LoadByte, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0xb6, 0x54, 0x24, 0x08}},  // movzx edx, byte ptr [rsp + 8]
    {Form::LoadByte, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0xb6, 0x55, 0x00}},  // movzx edx, byte ptr [r13]
    {Form::LoadByte, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0xb6, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movzx edx, byte ptr [r12 + r9*8 - 4096]
    {Form::LoadByte, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0xb6, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movzx edx, byte ptr [rbp + 74565]
    {Form::LoadByte, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb6, 0x08}},  // movzx r9d, byte ptr [rax]
    {Form::LoadByte, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0xb6, 0x4c, 0x24, 0x08}},  // movzx r9d, byte ptr [rsp + 8]
    {Form::LoadByte, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0xb6, 0x4d, 0x00}},  // movzx r9d, byte ptr [r13]
    {Form::LoadByte, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0xb6, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movzx r9d, byte ptr [r12 + r9*8 - 4096]
    {Form::LoadByte, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0xb6, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movzx r9d, byte ptr [rbp + 74565]
    {Form::LoadSByte, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x43, 0x08}},  // movsx rax, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x4b, 0x08}},  // movsx rcx, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x53, 0x08}},  // movsx rdx, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x5b, 0x08}},  // movsx rbx, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x63, 0x08}},  // movsx rsp, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x6b, 0x08}},  // movsx rbp, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x73, 0x08}},  // movsx rsi, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbe, 0x7b, 0x08}},  // movsx rdi, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x43, 0x08}},  // movsx r8, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x4b, 0x08}},  // movsx r9, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x53, 0x08}},  // movsx r10, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x5b, 0x08}},  // movsx r11, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x63, 0x08}},  // movsx r12, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x6b, 0x08}},  // movsx r13, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x73, 0x08}},  // movsx r14, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbe, 0x7b, 0x08}},  // movsx r15, byte ptr [rbx + 8]
    {Form::LoadSByte, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xbe, 0x10}},  // movsx rdx, byte ptr [rax]
    {Form::LoadSByte, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x48, 0x0f, 0xbe, 0x54, 0x24, 0x08}},  // movsx rdx, byte ptr [rsp + 8]
    {Form::LoadSByte, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x49, 0x0f, 0xbe, 0x55, 0x00}},  // movsx rdx, byte ptr [r13]
    {Form::LoadSByte, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x4b, 0x0f, 0xbe, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsx rdx, byte ptr [r12 + r9*8 - 4096]
    {Form::LoadSByte, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x48, 0x0f, 0xbe, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsx rdx, byte ptr [rbp + 74565]
    {Form::LoadSByte, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xbe, 0x08}},  // movsx r9, byte ptr [rax]
    {Form::LoadSByte, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x4c, 0x0f, 0xbe, 0x4c, 0x24, 0x08}},  // movsx r9, byte ptr [rsp + 8]
    {Form::LoadSByte, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x4d, 0x0f, 0xbe, 0x4d, 0x00}},  // movsx r9, byte ptr [r13]
    {Form::LoadSByte, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x4f, 0x0f, 0xbe, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsx r9, byte ptr [r12 + r9*8 - 4096]
    {Form::LoadSByte, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x4c, 0x0f, 0xbe, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movsx r9, byte ptr [rbp + 74565]
    {Form::LoadWord16, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x43, 0x08}},  // movzx eax, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x4b, 0x08}},  // movzx ecx, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x53, 0x08}},  // movzx edx, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x5b, 0x08}},  // movzx ebx, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x63, 0x08}},  // movzx esp, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x6b, 0x08}},  // movzx ebp, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x73, 0x08}},  // movzx esi, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0xb7, 0x7b, 0x08}},  // movzx edi, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x43, 0x08}},  // movzx r8d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x4b, 0x08}},  // movzx r9d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x53, 0x08}},  // movzx r10d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x5b, 0x08}},  // movzx r11d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x63, 0x08}},  // movzx r12d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x6b, 0x08}},  // movzx r13d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x73, 0x08}},  // movzx r14d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0xb7, 0x7b, 0x08}},  // movzx r15d, word ptr [rbx + 8]
    {Form::LoadWord16, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0xb7, 0x10}},  // movzx edx, word ptr [rax]
    {Form::LoadWord16, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0xb7, 0x54, 0x24, 0x08}},  // movzx edx, word ptr [rsp + 8]
    {Form::LoadWord16, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0xb7, 0x55, 0x00}},  // movzx edx, word ptr [r13]
    {Form::LoadWord16, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0xb7, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movzx edx, word ptr [r12 + r9*8 - 4096]
    {Form::LoadWord16, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0xb7, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movzx edx, word ptr [rbp + 74565]
    {Form::LoadWord16, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0xb7, 0x08}},  // movzx r9d, word ptr [rax]
    {Form::LoadWord16, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0xb7, 0x4c, 0x24, 0x08}},  // movzx r9d, word ptr [rsp + 8]
    {Form::LoadWord16, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0xb7, 0x4d, 0x00}},  // movzx r9d, word ptr [r13]
    {Form::LoadWord16, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0xb7, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movzx r9d, word ptr [r12 + r9*8 - 4096]
    {Form::LoadWord16, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0xb7, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movzx r9d, word ptr [rbp + 74565]
    {Form::LoadSWord16, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x43, 0x08}},  // movsx rax, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x4b, 0x08}},  // movsx rcx, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x53, 0x08}},  // movsx rdx, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x5b, 0x08}},  // movsx rbx, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x63, 0x08}},  // movsx rsp, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x6b, 0x08}},  // movsx rbp, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x73, 0x08}},  // movsx rsi, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x48, 0x0f, 0xbf, 0x7b, 0x08}},  // movsx rdi, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x43, 0x08}},  // movsx r8, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x4b, 0x08}},  // movsx r9, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x53, 0x08}},  // movsx r10, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x5b, 0x08}},  // movsx r11, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x63, 0x08}},  // movsx r12, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x6b, 0x08}},  // movsx r13, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x73, 0x08}},  // movsx r14, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x4c, 0x0f, 0xbf, 0x7b, 0x08}},  // movsx r15, word ptr [rbx + 8]
    {Form::LoadSWord16, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x48, 0x0f, 0xbf, 0x10}},  // movsx rdx, word ptr [rax]
    {Form::LoadSWord16, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x48, 0x0f, 0xbf, 0x54, 0x24, 0x08}},  // movsx rdx, word ptr [rsp + 8]
    {Form::LoadSWord16, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x49, 0x0f, 0xbf, 0x55, 0x00}},  // movsx rdx, word ptr [r13]
    {Form::LoadSWord16, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x4b, 0x0f, 0xbf, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsx rdx, word ptr [r12 + r9*8 - 4096]
    {Form::LoadSWord16, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x48, 0x0f, 0xbf, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsx rdx, word ptr [rbp + 74565]
    {Form::LoadSWord16, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x4c, 0x0f, 0xbf, 0x08}},  // movsx r9, word ptr [rax]
    {Form::LoadSWord16, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x4c, 0x0f, 0xbf, 0x4c, 0x24, 0x08}},  // movsx r9, word ptr [rsp + 8]
    {Form::LoadSWord16, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x4d, 0x0f, 0xbf, 0x4d, 0x00}},  // movsx r9, word ptr [r13]
    {Form::LoadSWord16, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x4f, 0x0f, 0xbf, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsx r9, word ptr [r12 + r9*8 - 4096]
    {Form::LoadSWord16, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x4c, 0x0f, 0xbf, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movsx r9, word ptr [rbp + 74565]
    {Form::LoadSDword, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x43, 0x08}},  // movsxd rax, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x4b, 0x08}},  // movsxd rcx, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x53, 0x08}},  // movsxd rdx, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x5b, 0x08}},  // movsxd rbx, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x63, 0x08}},  // movsxd rsp, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x6b, 0x08}},  // movsxd rbp, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x73, 0x08}},  // movsxd rsi, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x63, 0x7b, 0x08}},  // movsxd rdi, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x43, 0x08}},  // movsxd r8, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x4b, 0x08}},  // movsxd r9, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x53, 0x08}},  // movsxd r10, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x5b, 0x08}},  // movsxd r11, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x63, 0x08}},  // movsxd r12, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x6b, 0x08}},  // movsxd r13, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x73, 0x08}},  // movsxd r14, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x63, 0x7b, 0x08}},  // movsxd r15, dword ptr [rbx + 8]
    {Form::LoadSDword, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x63, 0x10}},  // movsxd rdx, dword ptr [rax]
    {Form::LoadSDword, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x63, 0x54, 0x24, 0x08}},  // movsxd rdx, dword ptr [rsp + 8]
    {Form::LoadSDword, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x63, 0x55, 0x00}},  // movsxd rdx, dword ptr [r13]
    {Form::LoadSDword, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x63, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsxd rdx, dword ptr [r12 + r9*8 - 4096]
    {Form::LoadSDword, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x63, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsxd rdx, dword ptr [rbp + 74565]
    {Form::LoadSDword, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x63, 0x08}},  // movsxd r9, dword ptr [rax]
    {Form::LoadSDword, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x63, 0x4c, 0x24, 0x08}},  // movsxd r9, dword ptr [rsp + 8]
    {Form::LoadSDword, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x63, 0x4d, 0x00}},  // movsxd r9, dword ptr [r13]
    {Form::LoadSDword, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x63, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsxd r9, dword ptr [r12 + r9*8 - 4096]
    {Form::LoadSDword, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x63, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movsxd r9, dword ptr [rbp + 74565]
    {Form::Store, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x43, 0x08}},  // mov qword ptr [rbx + 8], rax
    {Form::Store, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x4b, 0x08}},  // mov qword ptr [rbx + 8], rcx
    {Form::Store, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x53, 0x08}},  // mov qword ptr [rbx + 8], rdx
    {Form::Store, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x5b, 0x08}},  // mov qword ptr [rbx + 8], rbx
    {Form::Store, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x63, 0x08}},  // mov qword ptr [rbx + 8], rsp
    {Form::Store, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x6b, 0x08}},  // mov qword ptr [rbx + 8], rbp
    {Form::Store, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x73, 0x08}},  // mov qword ptr [rbx + 8], rsi
    {Form::Store, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x7b, 0x08}},  // mov qword ptr [rbx + 8], rdi
    {Form::Store, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x43, 0x08}},  // mov qword ptr [rbx + 8], r8
    {Form::Store, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x4b, 0x08}},  // mov qword ptr [rbx + 8], r9
    {Form::Store, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x53, 0x08}},  // mov qword ptr [rbx + 8], r10
    {Form::Store, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x5b, 0x08}},  // mov qword ptr [rbx + 8], r11
    {Form::Store, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x63, 0x08}},  // mov qword ptr [rbx + 8], r12
    {Form::Store, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x6b, 0x08}},  // mov qword ptr [rbx + 8], r13
    {Form::Store, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x73, 0x08}},  // mov qword ptr [rbx + 8], r14
    {Form::Store, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x89, 0x7b, 0x08}},  // mov qword ptr [rbx + 8], r15
    {Form::Store, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x89, 0x10}},  // mov qword ptr [rax], rdx
    {Form::Store, 0, 2, 0, 0, 255, 1, 8, 0, 4, {0x48, 0x89, 0x50, 0x08}},  // mov qword ptr [rax + 8], rdx
    {Form::Store, 0, 2, 0, 0, 255, 1, -128, 0, 4, {0x48, 0x89, 0x50, 0x80}},  // mov qword ptr [rax - 128], rdx
    {Form::Store, 0, 2, 0, 0, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x90, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rax + 74565], rdx
    {Form::Store, 0, 2, 0, 1, 255, 1, 0, 0, 3, {0x48, 0x89, 0x11}},  // mov qword ptr [rcx], rdx
    {Form::Store, 0, 2, 0, 1, 255, 1, 8, 0, 4, {0x48, 0x89, 0x51, 0x08}},  // mov qword ptr [rcx + 8], rdx
    {Form::Store, 0, 2, 0, 1, 255, 1, -128, 0, 4, {0x48, 0x89, 0x51, 0x80}},  // mov qword ptr [rcx - 128], rdx
    {Form::Store, 0, 2, 0, 1, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x91, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rcx + 74565], rdx
    {Form::Store, 0, 2, 0, 2, 255, 1, 0, 0, 3, {0x48, 0x89, 0x12}},  // mov qword ptr [rdx], rdx
    {Form::Store, 0, 2, 0, 2, 255, 1, 8, 0, 4, {0x48, 0x89, 0x52, 0x08}},  // mov qword ptr [rdx + 8], rdx
    {Form::Store, 0, 2, 0, 2, 255, 1, -128, 0, 4, {0x48, 0x89, 0x52, 0x80}},  // mov qword ptr [rdx - 128], rdx
    {Form::Store, 0, 2, 0, 2, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x92, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rdx + 74565], rdx
    {Form::Store, 0, 2, 0, 3, 255, 1, 0, 0, 3, {0x48, 0x89, 0x13}},  // mov qword ptr [rbx], rdx
    {Form::Store, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x89, 0x53, 0x08}},  // mov qword ptr [rbx + 8], rdx
    {Form::Store, 0, 2, 0, 3, 255, 1, -128, 0, 4, {0x48, 0x89, 0x53, 0x80}},  // mov qword ptr [rbx - 128], rdx
    {Form::Store, 0, 2, 0, 3, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x93, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rbx + 74565], rdx
    {Form::Store, 0, 2, 0, 4, 255, 1, 0, 0, 4, {0x48, 0x89, 0x14, 0x24}},  // mov qword ptr [rsp], rdx
    {Form::Store, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x89, 0x54, 0x24, 0x08}},  // mov qword ptr [rsp + 8], rdx
    {Form::Store, 0, 2, 0, 4, 255, 1, -128, 0, 5, {0x48, 0x89, 0x54, 0x24, 0x80}},  // mov qword ptr [rsp - 128], rdx
    {Form::Store, 0, 2, 0, 4, 255, 1, 74565, 0, 8, {0x48, 0x89, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rsp + 74565], rdx
    {Form::Store, 0, 2, 0, 5, 255, 1, 0, 0, 4, {0x48, 0x89, 0x55, 0x00}},  // mov qword ptr [rbp], rdx
    {Form::Store, 0, 2, 0, 5, 255, 1, 8, 0, 4, {0x48, 0x89, 0x55, 0x08}},  // mov qword ptr [rbp + 8], rdx
    {Form::Store, 0, 2, 0, 5, 255, 1, -128, 0, 4, {0x48, 0x89, 0x55, 0x80}},  // mov qword ptr [rbp - 128], rdx
    {Form::Store, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rbp + 74565], rdx
    {Form::Store, 0, 2, 0, 6, 255, 1, 0, 0, 3, {0x48, 0x89, 0x16}},  // mov qword ptr [rsi], rdx
    {Form::Store, 0, 2, 0, 6, 255, 1, 8, 0, 4, {0x48, 0x89, 0x56, 0x08}},  // mov qword ptr [rsi + 8], rdx
    {Form::Store, 0, 2, 0, 6, 255, 1, -128, 0, 4, {0x48, 0x89, 0x56, 0x80}},  // mov qword ptr [rsi - 128], rdx
    {Form::Store, 0, 2, 0, 6, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x96, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rsi + 74565], rdx
    {Form::Store, 0, 2, 0, 7, 255, 1, 0, 0, 3, {0x48, 0x89, 0x17}},  // mov qword ptr [rdi], rdx
    {Form::Store, 0, 2, 0, 7, 255, 1, 8, 0, 4, {0x48, 0x89, 0x57, 0x08}},  // mov qword ptr [rdi + 8], rdx
    {Form::Store, 0, 2, 0, 7, 255, 1, -128, 0, 4, {0x48, 0x89, 0x57, 0x80}},  // mov qword ptr [rdi - 128], rdx
    {Form::Store, 0, 2, 0, 7, 255, 1, 74565, 0, 7, {0x48, 0x89, 0x97, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rdi + 74565], rdx
    {Form::Store, 0, 2, 0, 8, 255, 1, 0, 0, 3, {0x49, 0x89, 0x10}},  // mov qword ptr [r8], rdx
    {Form::Store, 0, 2, 0, 8, 255, 1, 8, 0, 4, {0x49, 0x89, 0x50, 0x08}},  // mov qword ptr [r8 + 8], rdx
    {Form::Store, 0, 2, 0, 8, 255, 1, -128, 0, 4, {0x49, 0x89, 0x50, 0x80}},  // mov qword ptr [r8 - 128], rdx
    {Form::Store, 0, 2, 0, 8, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x90, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r8 + 74565], rdx
    {Form::Store, 0, 2, 0, 9, 255, 1, 0, 0, 3, {0x49, 0x89, 0x11}},  // mov qword ptr [r9], rdx
    {Form::Store, 0, 2, 0, 9, 255, 1, 8, 0, 4, {0x49, 0x89, 0x51, 0x08}},  // mov qword ptr [r9 + 8], rdx
    {Form::Store, 0, 2, 0, 9, 255, 1, -128, 0, 4, {0x49, 0x89, 0x51, 0x80}},  // mov qword ptr [r9 - 128], rdx
    {Form::Store, 0, 2, 0, 9, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x91, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r9 + 74565], rdx
    {Form::Store, 0, 2, 0, 10, 255, 1, 0, 0, 3, {0x49, 0x89, 0x12}},  // mov qword ptr [r10], rdx
    {Form::Store, 0, 2, 0, 10, 255, 1, 8, 0, 4, {0x49, 0x89, 0x52, 0x08}},  // mov qword ptr [r10 + 8], rdx
    {Form::Store, 0, 2, 0, 10, 255, 1, -128, 0, 4, {0x49, 0x89, 0x52, 0x80}},  // mov qword ptr [r10 - 128], rdx
    {Form::Store, 0, 2, 0, 10, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x92, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r10 + 74565], rdx
    {Form::Store, 0, 2, 0, 11, 255, 1, 0, 0, 3, {0x49, 0x89, 0x13}},  // mov qword ptr [r11], rdx
    {Form::Store, 0, 2, 0, 11, 255, 1, 8, 0, 4, {0x49, 0x89, 0x53, 0x08}},  // mov qword ptr [r11 + 8], rdx
    {Form::Store, 0, 2, 0, 11, 255, 1, -128, 0, 4, {0x49, 0x89, 0x53, 0x80}},  // mov qword ptr [r11 - 128], rdx
    {Form::Store, 0, 2, 0, 11, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x93, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r11 + 74565], rdx
    {Form::Store, 0, 2, 0, 12, 255, 1, 0, 0, 4, {0x49, 0x89, 0x14, 0x24}},  // mov qword ptr [r12], rdx
    {Form::Store, 0, 2, 0, 12, 255, 1, 8, 0, 5, {0x49, 0x89, 0x54, 0x24, 0x08}},  // mov qword ptr [r12 + 8], rdx
    {Form::Store, 0, 2, 0, 12, 255, 1, -128, 0, 5, {0x49, 0x89, 0x54, 0x24, 0x80}},  // mov qword ptr [r12 - 128], rdx
    {Form::Store, 0, 2, 0, 12, 255, 1, 74565, 0, 8, {0x49, 0x89, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r12 + 74565], rdx
    {Form::Store, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x89, 0x55, 0x00}},  // mov qword ptr [r13], rdx
    {Form::Store, 0, 2, 0, 13, 255, 1, 8, 0, 4, {0x49, 0x89, 0x55, 0x08}},  // mov qword ptr [r13 + 8], rdx
    {Form::Store, 0, 2, 0, 13, 255, 1, -128, 0, 4, {0x49, 0x89, 0x55, 0x80}},  // mov qword ptr [r13 - 128], rdx
    {Form::Store, 0, 2, 0, 13, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r13 + 74565], rdx
    {Form::Store, 0, 2, 0, 14, 255, 1, 0, 0, 3, {0x49, 0x89, 0x16}},  // mov qword ptr [r14], rdx
    {Form::Store, 0, 2, 0, 14, 255, 1, 8, 0, 4, {0x49, 0x89, 0x56, 0x08}},  // mov qword ptr [r14 + 8], rdx
    {Form::Store, 0, 2, 0, 14, 255, 1, -128, 0, 4, {0x49, 0x89, 0x56, 0x80}},  // mov qword ptr [r14 - 128], rdx
    {Form::Store, 0, 2, 0, 14, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x96, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r14 + 74565], rdx
    {Form::Store, 0, 2, 0, 15, 255, 1, 0, 0, 3, {0x49, 0x89, 0x17}},  // mov qword ptr [r15], rdx
    {Form::Store, 0, 2, 0, 15, 255, 1, 8, 0, 4, {0x49, 0x89, 0x57, 0x08}},  // mov qword ptr [r15 + 8], rdx
    {Form::Store, 0, 2, 0, 15, 255, 1, -128, 0, 4, {0x49, 0x89, 0x57, 0x80}},  // mov qword ptr [r15 - 128], rdx
    {Form::Store, 0, 2, 0, 15, 255, 1, 74565, 0, 7, {0x49, 0x89, 0x97, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [r15 + 74565], rdx
    {Form::Store, 0, 2, 0, 0, 0, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xc0, 0x10}},  // mov qword ptr [rax + rax*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 1, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xc8, 0x10}},  // mov qword ptr [rax + rcx*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 2, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xd0, 0x10}},  // mov qword ptr [rax + rdx*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 3, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xd8, 0x10}},  // mov qword ptr [rax + rbx*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 5, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xe8, 0x10}},  // mov qword ptr [rax + rbp*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 6, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xf0, 0x10}},  // mov qword ptr [rax + rsi*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 7, 8, 16, 0, 5, {0x48, 0x89, 0x54, 0xf8, 0x10}},  // mov qword ptr [rax + rdi*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 8, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xc0, 0x10}},  // mov qword ptr [rax + r8*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 9, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xc8, 0x10}},  // mov qword ptr [rax + r9*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 10, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xd0, 0x10}},  // mov qword ptr [rax + r10*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 11, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xd8, 0x10}},  // mov qword ptr [rax + r11*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 12, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xe0, 0x10}},  // mov qword ptr [rax + r12*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 13, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xe8, 0x10}},  // mov qword ptr [rax + r13*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 14, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xf0, 0x10}},  // mov qword ptr [rax + r14*8 + 16], rdx
    {Form::Store, 0, 2, 0, 0, 15, 8, 16, 0, 5, {0x4a, 0x89, 0x54, 0xf8, 0x10}},  // mov qword ptr [rax + r15*8 + 16], rdx
    {Form::Store, 0, 2, 0, 12, 13, 1, -8, 0, 5, {0x4b, 0x89, 0x54, 0x2c, 0xf8}},  // mov qword ptr [r12 + r13*1 - 8], rdx
    {Form::Store, 0, 2, 0, 12, 13, 2, -8, 0, 5, {0x4b, 0x89, 0x54, 0x6c, 0xf8}},  // mov qword ptr [r12 + r13*2 - 8], rdx
    {Form::Store, 0, 2, 0, 12, 13, 4, -8, 0, 5, {0x4b, 0x89, 0x54, 0xac, 0xf8}},  // mov qword ptr [r12 + r13*4 - 8], rdx
    {Form::Store, 0, 2, 0, 12, 13, 8, -8, 0, 5, {0x4b, 0x89, 0x54, 0xec, 0xf8}},  // mov qword ptr [r12 + r13*8 - 8], rdx
    {Form::Store, 0, 2, 0, 4, 0, 1, 0, 0, 4, {0x48, 0x89, 0x14, 0x04}},  // mov qword ptr [rsp + rax*1], rdx
    {Form::Store, 0, 2, 0, 5, 9, 4, 0, 0, 5, {0x4a, 0x89, 0x54, 0x8d, 0x00}},  // mov qword ptr [rbp + r9*4], rdx
    {Form::Store, 0, 2, 0, 13, 15, 8, 305419896, 0, 8, {0x4b, 0x89, 0x94, 0xfd, 0x78, 0x56, 0x34, 0x12}},  // mov qword ptr [r13 + r15*8 + 305419896], rdx
    {Form::Store, 0, 2, 0, 4, 12, 2, 127, 0, 5, {0x4a, 0x89, 0x54, 0x64, 0x7f}},  // mov qword ptr [rsp + r12*2 + 127], rdx
    {Form::Store, 0, 2, 0, 12, 5, 1, 128, 0, 8, {0x49, 0x89, 0x94, 0x2c, 0x80, 0x00, 0x00, 0x00}},  // mov qword ptr [r12 + rbp*1 + 128], rdx
    {Form::Store, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x89, 0x08}},  // mov qword ptr [rax], r9
    {Form::Store, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x89, 0x4c, 0x24, 0x08}},  // mov qword ptr [rsp + 8], r9
    {Form::Store, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x89, 0x4d, 0x00}},  // mov qword ptr [r13], r9
    {Form::Store, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x89, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov qword ptr [r12 + r9*8 - 4096], r9
    {Form::Store, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x89, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov qword ptr [rbp + 74565], r9
    {Form::Store32, 0, 0, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x43, 0x08}},  // mov dword ptr [rbx + 8], eax
    {Form::Store32, 0, 1, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x4b, 0x08}},  // mov dword ptr [rbx + 8], ecx
    {Form::Store32, 0, 2, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x53, 0x08}},  // mov dword ptr [rbx + 8], edx
    {Form::Store32, 0, 3, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x5b, 0x08}},  // mov dword ptr [rbx + 8], ebx
    {Form::Store32, 0, 4, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x63, 0x08}},  // mov dword ptr [rbx + 8], esp
    {Form::Store32, 0, 5, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x6b, 0x08}},  // mov dword ptr [rbx + 8], ebp
    {Form::Store32, 0, 6, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x73, 0x08}},  // mov dword ptr [rbx + 8], esi
    {Form::Store32, 0, 7, 0, 3, 255, 1, 8, 0, 3, {0x89, 0x7b, 0x08}},  // mov dword ptr [rbx + 8], edi
    {Form::Store32, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x43, 0x08}},  // mov dword ptr [rbx + 8], r8d
    {Form::Store32, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x4b, 0x08}},  // mov dword ptr [rbx + 8], r9d
    {Form::Store32, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x53, 0x08}},  // mov dword ptr [rbx + 8], r10d
    {Form::Store32, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x5b, 0x08}},  // mov dword ptr [rbx + 8], r11d
    {Form::Store32, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x63, 0x08}},  // mov dword ptr [rbx + 8], r12d
    {Form::Store32, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x6b, 0x08}},  // mov dword ptr [rbx + 8], r13d
    {Form::Store32, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x73, 0x08}},  // mov dword ptr [rbx + 8], r14d
    {Form::Store32, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x89, 0x7b, 0x08}},  // mov dword ptr [rbx + 8], r15d
    {Form::Store32, 0, 2, 0, 0, 255, 1, 0, 0, 2, {0x89, 0x10}},  // mov dword ptr [rax], edx
    {Form::Store32, 0, 2, 0, 4, 255, 1, 8, 0, 4, {0x89, 0x54, 0x24, 0x08}},  // mov dword ptr [rsp + 8], edx
    {Form::Store32, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x41, 0x89, 0x55, 0x00}},  // mov dword ptr [r13], edx
    {Form::Store32, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x43, 0x89, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov dword ptr [r12 + r9*8 - 4096], edx
    {Form::Store32, 0, 2, 0, 5, 255, 1, 74565, 0, 6, {0x89, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov dword ptr [rbp + 74565], edx
    {Form::Store32, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x44, 0x89, 0x08}},  // mov dword ptr [rax], r9d
    {Form::Store32, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x44, 0x89, 0x4c, 0x24, 0x08}},  // mov dword ptr [rsp + 8], r9d
    {Form::Store32, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x45, 0x89, 0x4d, 0x00}},  // mov dword ptr [r13], r9d
    {Form::Store32, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x47, 0x89, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov dword ptr [r12 + r9*8 - 4096], r9d
    {Form::Store32, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x44, 0x89, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov dword ptr [rbp + 74565], r9d
    {Form::Store16, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x43, 0x08}},  // mov word ptr [rbx + 8], ax
    {Form::Store16, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x4b, 0x08}},  // mov word ptr [rbx + 8], cx
    {Form::Store16, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x53, 0x08}},  // mov word ptr [rbx + 8], dx
    {Form::Store16, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x5b, 0x08}},  // mov word ptr [rbx + 8], bx
    {Form::Store16, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x63, 0x08}},  // mov word ptr [rbx + 8], sp
    {Form::Store16, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x6b, 0x08}},  // mov word ptr [rbx + 8], bp
    {Form::Store16, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x73, 0x08}},  // mov word ptr [rbx + 8], si
    {Form::Store16, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x66, 0x89, 0x7b, 0x08}},  // mov word ptr [rbx + 8], di
    {Form::Store16, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x43, 0x08}},  // mov word ptr [rbx + 8], r8w
    {Form::Store16, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x4b, 0x08}},  // mov word ptr [rbx + 8], r9w
    {Form::Store16, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x53, 0x08}},  // mov word ptr [rbx + 8], r10w
    {Form::Store16, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x5b, 0x08}},  // mov word ptr [rbx + 8], r11w
    {Form::Store16, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x63, 0x08}},  // mov word ptr [rbx + 8], r12w
    {Form::Store16, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x6b, 0x08}},  // mov word ptr [rbx + 8], r13w
    {Form::Store16, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x73, 0x08}},  // mov word ptr [rbx + 8], r14w
    {Form::Store16, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x44, 0x89, 0x7b, 0x08}},  // mov word ptr [rbx + 8], r15w
    {Form::Store16, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x66, 0x89, 0x10}},  // mov word ptr [rax], dx
    {Form::Store16, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x66, 0x89, 0x54, 0x24, 0x08}},  // mov word ptr [rsp + 8], dx
    {Form::Store16, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x66, 0x41, 0x89, 0x55, 0x00}},  // mov word ptr [r13], dx
    {Form::Store16, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x66, 0x43, 0x89, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov word ptr [r12 + r9*8 - 4096], dx
    {Form::Store16, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x66, 0x89, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov word ptr [rbp + 74565], dx
    {Form::Store16, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x44, 0x89, 0x08}},  // mov word ptr [rax], r9w
    {Form::Store16, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x44, 0x89, 0x4c, 0x24, 0x08}},  // mov word ptr [rsp + 8], r9w
    {Form::Store16, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x66, 0x45, 0x89, 0x4d, 0x00}},  // mov word ptr [r13], r9w
    {Form::Store16, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x66, 0x47, 0x89, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov word ptr [r12 + r9*8 - 4096], r9w
    {Form::Store16, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x44, 0x89, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov word ptr [rbp + 74565], r9w
    {Form::StoreByte, 0, 0, 0, 3, 255, 1, 8, 0, 3, {0x88, 0x43, 0x08}},  // mov byte ptr [rbx + 8], al
    {Form::StoreByte, 0, 1, 0, 3, 255, 1, 8, 0, 3, {0x88, 0x4b, 0x08}},  // mov byte ptr [rbx + 8], cl
    {Form::StoreByte, 0, 2, 0, 3, 255, 1, 8, 0, 3, {0x88, 0x53, 0x08}},  // mov byte ptr [rbx + 8], dl
    {Form::StoreByte, 0, 3, 0, 3, 255, 1, 8, 0, 3, {0x88, 0x5b, 0x08}},  // mov byte ptr [rbx + 8], bl
    {Form::StoreByte, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x40, 0x88, 0x63, 0x08}},  // mov byte ptr [rbx + 8], spl
    {Form::StoreByte, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x40, 0x88, 0x6b, 0x08}},  // mov byte ptr [rbx + 8], bpl
    {Form::StoreByte, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x40, 0x88, 0x73, 0x08}},  // mov byte ptr [rbx + 8], sil
    {Form::StoreByte, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x40, 0x88, 0x7b, 0x08}},  // mov byte ptr [rbx + 8], dil
    {Form::StoreByte, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x43, 0x08}},  // mov byte ptr [rbx + 8], r8b
    {Form::StoreByte, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x4b, 0x08}},  // mov byte ptr [rbx + 8], r9b
    {Form::StoreByte, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x53, 0x08}},  // mov byte ptr [rbx + 8], r10b
    {Form::StoreByte, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x5b, 0x08}},  // mov byte ptr [rbx + 8], r11b
    {Form::StoreByte, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x63, 0x08}},  // mov byte ptr [rbx + 8], r12b
    {Form::StoreByte, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x6b, 0x08}},  // mov byte ptr [rbx + 8], r13b
    {Form::StoreByte, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x73, 0x08}},  // mov byte ptr [rbx + 8], r14b
    {Form::StoreByte, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x44, 0x88, 0x7b, 0x08}},  // mov byte ptr [rbx + 8], r15b
    {Form::StoreByte, 0, 2, 0, 0, 255, 1, 0, 0, 2, {0x88, 0x10}},  // mov byte ptr [rax], dl
    {Form::StoreByte, 0, 2, 0, 4, 255, 1, 8, 0, 4, {0x88, 0x54, 0x24, 0x08}},  // mov byte ptr [rsp + 8], dl
    {Form::StoreByte, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x41, 0x88, 0x55, 0x00}},  // mov byte ptr [r13], dl
    {Form::StoreByte, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x43, 0x88, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov byte ptr [r12 + r9*8 - 4096], dl
    {Form::StoreByte, 0, 2, 0, 5, 255, 1, 74565, 0, 6, {0x88, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mov byte ptr [rbp + 74565], dl
    {Form::StoreByte, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x44, 0x88, 0x08}},  // mov byte ptr [rax], r9b
    {Form::StoreByte, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x44, 0x88, 0x4c, 0x24, 0x08}},  // mov byte ptr [rsp + 8], r9b
    {Form::StoreByte, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x45, 0x88, 0x4d, 0x00}},  // mov byte ptr [r13], r9b
    {Form::StoreByte, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x47, 0x88, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mov byte ptr [r12 + r9*8 - 4096], r9b
    {Form::StoreByte, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x44, 0x88, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mov byte ptr [rbp + 74565], r9b
    {Form::Lea, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x43, 0x08}},  // lea rax, [rbx + 8]
    {Form::Lea, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x4b, 0x08}},  // lea rcx, [rbx + 8]
    {Form::Lea, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x53, 0x08}},  // lea rdx, [rbx + 8]
    {Form::Lea, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x5b, 0x08}},  // lea rbx, [rbx + 8]
    {Form::Lea, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x63, 0x08}},  // lea rsp, [rbx + 8]
    {Form::Lea, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x6b, 0x08}},  // lea rbp, [rbx + 8]
    {Form::Lea, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x73, 0x08}},  // lea rsi, [rbx + 8]
    {Form::Lea, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x7b, 0x08}},  // lea rdi, [rbx + 8]
    {Form::Lea, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x43, 0x08}},  // lea r8, [rbx + 8]
    {Form::Lea, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x4b, 0x08}},  // lea r9, [rbx + 8]
    {Form::Lea, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x53, 0x08}},  // lea r10, [rbx + 8]
    {Form::Lea, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x5b, 0x08}},  // lea r11, [rbx + 8]
    {Form::Lea, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x63, 0x08}},  // lea r12, [rbx + 8]
    {Form::Lea, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x6b, 0x08}},  // lea r13, [rbx + 8]
    {Form::Lea, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x73, 0x08}},  // lea r14, [rbx + 8]
    {Form::Lea, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x8d, 0x7b, 0x08}},  // lea r15, [rbx + 8]
    {Form::Lea, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x10}},  // lea rdx, [rax]
    {Form::Lea, 0, 2, 0, 0, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x50, 0x08}},  // lea rdx, [rax + 8]
    {Form::Lea, 0, 2, 0, 0, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x50, 0x80}},  // lea rdx, [rax - 128]
    {Form::Lea, 0, 2, 0, 0, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x90, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rax + 74565]
    {Form::Lea, 0, 2, 0, 1, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x11}},  // lea rdx, [rcx]
    {Form::Lea, 0, 2, 0, 1, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x51, 0x08}},  // lea rdx, [rcx + 8]
    {Form::Lea, 0, 2, 0, 1, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x51, 0x80}},  // lea rdx, [rcx - 128]
    {Form::Lea, 0, 2, 0, 1, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x91, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rcx + 74565]
    {Form::Lea, 0, 2, 0, 2, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x12}},  // lea rdx, [rdx]
    {Form::Lea, 0, 2, 0, 2, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x52, 0x08}},  // lea rdx, [rdx + 8]
    {Form::Lea, 0, 2, 0, 2, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x52, 0x80}},  // lea rdx, [rdx - 128]
    {Form::Lea, 0, 2, 0, 2, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x92, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rdx + 74565]
    {Form::Lea, 0, 2, 0, 3, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x13}},  // lea rdx, [rbx]
    {Form::Lea, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x53, 0x08}},  // lea rdx, [rbx + 8]
    {Form::Lea, 0, 2, 0, 3, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x53, 0x80}},  // lea rdx, [rbx - 128]
    {Form::Lea, 0, 2, 0, 3, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x93, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rbx + 74565]
    {Form::Lea, 0, 2, 0, 4, 255, 1, 0, 0, 4, {0x48, 0x8d, 0x14, 0x24}},  // lea rdx, [rsp]
    {Form::Lea, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x8d, 0x54, 0x24, 0x08}},  // lea rdx, [rsp + 8]
    {Form::Lea, 0, 2, 0, 4, 255, 1, -128, 0, 5, {0x48, 0x8d, 0x54, 0x24, 0x80}},  // lea rdx, [rsp - 128]
    {Form::Lea, 0, 2, 0, 4, 255, 1, 74565, 0, 8, {0x48, 0x8d, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rsp + 74565]
    {Form::Lea, 0, 2, 0, 5, 255, 1, 0, 0, 4, {0x48, 0x8d, 0x55, 0x00}},  // lea rdx, [rbp]
    {Form::Lea, 0, 2, 0, 5, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x55, 0x08}},  // lea rdx, [rbp + 8]
    {Form::Lea, 0, 2, 0, 5, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x55, 0x80}},  // lea rdx, [rbp - 128]
    {Form::Lea, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x95, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rbp + 74565]
    {Form::Lea, 0, 2, 0, 6, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x16}},  // lea rdx, [rsi]
    {Form::Lea, 0, 2, 0, 6, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x56, 0x08}},  // lea rdx, [rsi + 8]
    {Form::Lea, 0, 2, 0, 6, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x56, 0x80}},  // lea rdx, [rsi - 128]
    {Form::Lea, 0, 2, 0, 6, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x96, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rsi + 74565]
    {Form::Lea, 0, 2, 0, 7, 255, 1, 0, 0, 3, {0x48, 0x8d, 0x17}},  // lea rdx, [rdi]
    {Form::Lea, 0, 2, 0, 7, 255, 1, 8, 0, 4, {0x48, 0x8d, 0x57, 0x08}},  // lea rdx, [rdi + 8]
    {Form::Lea, 0, 2, 0, 7, 255, 1, -128, 0, 4, {0x48, 0x8d, 0x57, 0x80}},  // lea rdx, [rdi - 128]
    {Form::Lea, 0, 2, 0, 7, 255, 1, 74565, 0, 7, {0x48, 0x8d, 0x97, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [rdi + 74565]
    {Form::Lea, 0, 2, 0, 8, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x10}},  // lea rdx, [r8]
    {Form::Lea, 0, 2, 0, 8, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x50, 0x08}},  // lea rdx, [r8 + 8]
    {Form::Lea, 0, 2, 0, 8, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x50, 0x80}},  // lea rdx, [r8 - 128]
    {Form::Lea, 0, 2, 0, 8, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x90, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r8 + 74565]
    {Form::Lea, 0, 2, 0, 9, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x11}},  // lea rdx, [r9]
    {Form::Lea, 0, 2, 0, 9, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x51, 0x08}},  // lea rdx, [r9 + 8]
    {Form::Lea, 0, 2, 0, 9, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x51, 0x80}},  // lea rdx, [r9 - 128]
    {Form::Lea, 0, 2, 0, 9, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x91, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r9 + 74565]
    {Form::Lea, 0, 2, 0, 10, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x12}},  // lea rdx, [r10]
    {Form::Lea, 0, 2, 0, 10, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x52, 0x08}},  // lea rdx, [r10 + 8]
    {Form::Lea, 0, 2, 0, 10, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x52, 0x80}},  // lea rdx, [r10 - 128]
    {Form::Lea, 0, 2, 0, 10, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x92, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r10 + 74565]
    {Form::Lea, 0, 2, 0, 11, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x13}},  // lea rdx, [r11]
    {Form::Lea, 0, 2, 0, 11, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x53, 0x08}},  // lea rdx, [r11 + 8]
    {Form::Lea, 0, 2, 0, 11, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x53, 0x80}},  // lea rdx, [r11 - 128]
    {Form::Lea, 0, 2, 0, 11, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x93, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r11 + 74565]
    {Form::Lea, 0, 2, 0, 12, 255, 1, 0, 0, 4, {0x49, 0x8d, 0x14, 0x24}},  // lea rdx, [r12]
    {Form::Lea, 0, 2, 0, 12, 255, 1, 8, 0, 5, {0x49, 0x8d, 0x54, 0x24, 0x08}},  // lea rdx, [r12 + 8]
    {Form::Lea, 0, 2, 0, 12, 255, 1, -128, 0, 5, {0x49, 0x8d, 0x54, 0x24, 0x80}},  // lea rdx, [r12 - 128]
    {Form::Lea, 0, 2, 0, 12, 255, 1, 74565, 0, 8, {0x49, 0x8d, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r12 + 74565]
    {Form::Lea, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x8d, 0x55, 0x00}},  // lea rdx, [r13]
    {Form::Lea, 0, 2, 0, 13, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x55, 0x08}},  // lea rdx, [r13 + 8]
    {Form::Lea, 0, 2, 0, 13, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x55, 0x80}},  // lea rdx, [r13 - 128]
    {Form::Lea, 0, 2, 0, 13, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x95, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r13 + 74565]
    {Form::Lea, 0, 2, 0, 14, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x16}},  // lea rdx, [r14]
    {Form::Lea, 0, 2, 0, 14, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x56, 0x08}},  // lea rdx, [r14 + 8]
    {Form::Lea, 0, 2, 0, 14, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x56, 0x80}},  // lea rdx, [r14 - 128]
    {Form::Lea, 0, 2, 0, 14, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x96, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r14 + 74565]
    {Form::Lea, 0, 2, 0, 15, 255, 1, 0, 0, 3, {0x49, 0x8d, 0x17}},  // lea rdx, [r15]
    {Form::Lea, 0, 2, 0, 15, 255, 1, 8, 0, 4, {0x49, 0x8d, 0x57, 0x08}},  // lea rdx, [r15 + 8]
    {Form::Lea, 0, 2, 0, 15, 255, 1, -128, 0, 4, {0x49, 0x8d, 0x57, 0x80}},  // lea rdx, [r15 - 128]
    {Form::Lea, 0, 2, 0, 15, 255, 1, 74565, 0, 7, {0x49, 0x8d, 0x97, 0x45, 0x23, 0x01, 0x00}},  // lea rdx, [r15 + 74565]
    {Form::Lea, 0, 2, 0, 0, 0, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xc0, 0x10}},  // lea rdx, [rax + rax*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 1, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xc8, 0x10}},  // lea rdx, [rax + rcx*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 2, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xd0, 0x10}},  // lea rdx, [rax + rdx*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 3, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xd8, 0x10}},  // lea rdx, [rax + rbx*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 5, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xe8, 0x10}},  // lea rdx, [rax + rbp*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 6, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xf0, 0x10}},  // lea rdx, [rax + rsi*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 7, 8, 16, 0, 5, {0x48, 0x8d, 0x54, 0xf8, 0x10}},  // lea rdx, [rax + rdi*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 8, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xc0, 0x10}},  // lea rdx, [rax + r8*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 9, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xc8, 0x10}},  // lea rdx, [rax + r9*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 10, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xd0, 0x10}},  // lea rdx, [rax + r10*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 11, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xd8, 0x10}},  // lea rdx, [rax + r11*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 12, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xe0, 0x10}},  // lea rdx, [rax + r12*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 13, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xe8, 0x10}},  // lea rdx, [rax + r13*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 14, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xf0, 0x10}},  // lea rdx, [rax + r14*8 + 16]
    {Form::Lea, 0, 2, 0, 0, 15, 8, 16, 0, 5, {0x4a, 0x8d, 0x54, 0xf8, 0x10}},  // lea rdx, [rax + r15*8 + 16]
    {Form::Lea, 0, 2, 0, 12, 13, 1, -8, 0, 5, {0x4b, 0x8d, 0x54, 0x2c, 0xf8}},  // lea rdx, [r12 + r13*1 - 8]
    {Form::Lea, 0, 2, 0, 12, 13, 2, -8, 0, 5, {0x4b, 0x8d, 0x54, 0x6c, 0xf8}},  // lea rdx, [r12 + r13*2 - 8]
    {Form::Lea, 0, 2, 0, 12, 13, 4, -8, 0, 5, {0x4b, 0x8d, 0x54, 0xac, 0xf8}},  // lea rdx, [r12 + r13*4 - 8]
    {Form::Lea, 0, 2, 0, 12, 13, 8, -8, 0, 5, {0x4b, 0x8d, 0x54, 0xec, 0xf8}},  // lea rdx, [r12 + r13*8 - 8]
    {Form::Lea, 0, 2, 0, 4, 0, 1, 0, 0, 4, {0x48, 0x8d, 0x14, 0x04}},  // lea rdx, [rsp + rax*1]
    {Form::Lea, 0, 2, 0, 5, 9, 4, 0, 0, 5, {0x4a, 0x8d, 0x54, 0x8d, 0x00}},  // lea rdx, [rbp + r9*4]
    {Form::Lea, 0, 2, 0, 13, 15, 8, 305419896, 0, 8, {0x4b, 0x8d, 0x94, 0xfd, 0x78, 0x56, 0x34, 0x12}},  // lea rdx, [r13 + r15*8 + 305419896]
    {Form::Lea, 0, 2, 0, 4, 12, 2, 127, 0, 5, {0x4a, 0x8d, 0x54, 0x64, 0x7f}},  // lea rdx, [rsp + r12*2 + 127]
    {Form::Lea, 0, 2, 0, 12, 5, 1, 128, 0, 8, {0x49, 0x8d, 0x94, 0x2c, 0x80, 0x00, 0x00, 0x00}},  // lea rdx, [r12 + rbp*1 + 128]
    {Form::Lea, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x8d, 0x08}},  // lea r9, [rax]
    {Form::Lea, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x8d, 0x4c, 0x24, 0x08}},  // lea r9, [rsp + 8]
    {Form::Lea, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x8d, 0x4d, 0x00}},  // lea r9, [r13]
    {Form::Lea, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x8d, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // lea r9, [r12 + r9*8 - 4096]
    {Form::Lea, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x8d, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // lea r9, [rbp + 74565]
    {Form::AluLoad, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x43, 0x08}},  // add rax, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x4b, 0x08}},  // add rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x53, 0x08}},  // add rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x5b, 0x08}},  // add rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x63, 0x08}},  // add rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x6b, 0x08}},  // add rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x73, 0x08}},  // add rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x03, 0x7b, 0x08}},  // add rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x43, 0x08}},  // add r8, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x4b, 0x08}},  // add r9, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x53, 0x08}},  // add r10, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x5b, 0x08}},  // add r11, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x63, 0x08}},  // add r12, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x6b, 0x08}},  // add r13, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x73, 0x08}},  // add r14, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x03, 0x7b, 0x08}},  // add r15, qword ptr [rbx + 8]
    {Form::AluLoad, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x03, 0x10}},  // add rdx, qword ptr [rax]
    {Form::AluLoad, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x03, 0x54, 0x24, 0x08}},  // add rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x03, 0x55, 0x00}},  // add rdx, qword ptr [r13]
    {Form::AluLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x03, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // add rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x03, 0x95, 0x45, 0x23, 0x01, 0x00}},  // add rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x03, 0x08}},  // add r9, qword ptr [rax]
    {Form::AluLoad, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x03, 0x4c, 0x24, 0x08}},  // add r9, qword ptr [rsp + 8]
    {Form::AluLoad, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x03, 0x4d, 0x00}},  // add r9, qword ptr [r13]
    {Form::AluLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x03, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // add r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x03, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // add r9, qword ptr [rbp + 74565]
    {Form::AluStore, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x43, 0x08}},  // add qword ptr [rbx + 8], rax
    {Form::AluStore, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x4b, 0x08}},  // add qword ptr [rbx + 8], rcx
    {Form::AluStore, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x53, 0x08}},  // add qword ptr [rbx + 8], rdx
    {Form::AluStore, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x5b, 0x08}},  // add qword ptr [rbx + 8], rbx
    {Form::AluStore, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x63, 0x08}},  // add qword ptr [rbx + 8], rsp
    {Form::AluStore, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x6b, 0x08}},  // add qword ptr [rbx + 8], rbp
    {Form::AluStore, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x73, 0x08}},  // add qword ptr [rbx + 8], rsi
    {Form::AluStore, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x01, 0x7b, 0x08}},  // add qword ptr [rbx + 8], rdi
    {Form::AluStore, 0, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x43, 0x08}},  // add qword ptr [rbx + 8], r8
    {Form::AluStore, 0, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x4b, 0x08}},  // add qword ptr [rbx + 8], r9
    {Form::AluStore, 0, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x53, 0x08}},  // add qword ptr [rbx + 8], r10
    {Form::AluStore, 0, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x5b, 0x08}},  // add qword ptr [rbx + 8], r11
    {Form::AluStore, 0, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x63, 0x08}},  // add qword ptr [rbx + 8], r12
    {Form::AluStore, 0, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x6b, 0x08}},  // add qword ptr [rbx + 8], r13
    {Form::AluStore, 0, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x73, 0x08}},  // add qword ptr [rbx + 8], r14
    {Form::AluStore, 0, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x01, 0x7b, 0x08}},  // add qword ptr [rbx + 8], r15
    {Form::AluStore, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x01, 0x10}},  // add qword ptr [rax], rdx
    {Form::AluStore, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x01, 0x54, 0x24, 0x08}},  // add qword ptr [rsp + 8], rdx
    {Form::AluStore, 0, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x01, 0x55, 0x00}},  // add qword ptr [r13], rdx
    {Form::AluStore, 0, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x01, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // add qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x01, 0x95, 0x45, 0x23, 0x01, 0x00}},  // add qword ptr [rbp + 74565], rdx
    {Form::AluStore, 0, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x01, 0x08}},  // add qword ptr [rax], r9
    {Form::AluStore, 0, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x01, 0x4c, 0x24, 0x08}},  // add qword ptr [rsp + 8], r9
    {Form::AluStore, 0, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x01, 0x4d, 0x00}},  // add qword ptr [r13], r9
    {Form::AluStore, 0, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x01, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // add qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 0, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x01, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // add qword ptr [rbp + 74565], r9
    {Form::AluLoad, 1, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x43, 0x08}},  // or rax, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x4b, 0x08}},  // or rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x53, 0x08}},  // or rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x5b, 0x08}},  // or rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x63, 0x08}},  // or rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x6b, 0x08}},  // or rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x73, 0x08}},  // or rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x0b, 0x7b, 0x08}},  // or rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x43, 0x08}},  // or r8, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x4b, 0x08}},  // or r9, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x53, 0x08}},  // or r10, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x5b, 0x08}},  // or r11, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x63, 0x08}},  // or r12, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x6b, 0x08}},  // or r13, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x73, 0x08}},  // or r14, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x0b, 0x7b, 0x08}},  // or r15, qword ptr [rbx + 8]
    {Form::AluLoad, 1, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x0b, 0x10}},  // or rdx, qword ptr [rax]
    {Form::AluLoad, 1, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x0b, 0x54, 0x24, 0x08}},  // or rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 1, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x0b, 0x55, 0x00}},  // or rdx, qword ptr [r13]
    {Form::AluLoad, 1, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x0b, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // or rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 1, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x0b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // or rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 1, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x0b, 0x08}},  // or r9, qword ptr [rax]
    {Form::AluLoad, 1, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x0b, 0x4c, 0x24, 0x08}},  // or r9, qword ptr [rsp + 8]
    {Form::AluLoad, 1, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x0b, 0x4d, 0x00}},  // or r9, qword ptr [r13]
    {Form::AluLoad, 1, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x0b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // or r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 1, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x0b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // or r9, qword ptr [rbp + 74565]
    {Form::AluStore, 1, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x43, 0x08}},  // or qword ptr [rbx + 8], rax
    {Form::AluStore, 1, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x4b, 0x08}},  // or qword ptr [rbx + 8], rcx
    {Form::AluStore, 1, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x53, 0x08}},  // or qword ptr [rbx + 8], rdx
    {Form::AluStore, 1, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x5b, 0x08}},  // or qword ptr [rbx + 8], rbx
    {Form::AluStore, 1, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x63, 0x08}},  // or qword ptr [rbx + 8], rsp
    {Form::AluStore, 1, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x6b, 0x08}},  // or qword ptr [rbx + 8], rbp
    {Form::AluStore, 1, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x73, 0x08}},  // or qword ptr [rbx + 8], rsi
    {Form::AluStore, 1, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x09, 0x7b, 0x08}},  // or qword ptr [rbx + 8], rdi
    {Form::AluStore, 1, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x43, 0x08}},  // or qword ptr [rbx + 8], r8
    {Form::AluStore, 1, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x4b, 0x08}},  // or qword ptr [rbx + 8], r9
    {Form::AluStore, 1, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x53, 0x08}},  // or qword ptr [rbx + 8], r10
    {Form::AluStore, 1, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x5b, 0x08}},  // or qword ptr [rbx + 8], r11
    {Form::AluStore, 1, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x63, 0x08}},  // or qword ptr [rbx + 8], r12
    {Form::AluStore, 1, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x6b, 0x08}},  // or qword ptr [rbx + 8], r13
    {Form::AluStore, 1, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x73, 0x08}},  // or qword ptr [rbx + 8], r14
    {Form::AluStore, 1, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x09, 0x7b, 0x08}},  // or qword ptr [rbx + 8], r15
    {Form::AluStore, 1, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x09, 0x10}},  // or qword ptr [rax], rdx
    {Form::AluStore, 1, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x09, 0x54, 0x24, 0x08}},  // or qword ptr [rsp + 8], rdx
    {Form::AluStore, 1, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x09, 0x55, 0x00}},  // or qword ptr [r13], rdx
    {Form::AluStore, 1, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x09, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // or qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 1, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x09, 0x95, 0x45, 0x23, 0x01, 0x00}},  // or qword ptr [rbp + 74565], rdx
    {Form::AluStore, 1, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x09, 0x08}},  // or qword ptr [rax], r9
    {Form::AluStore, 1, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x09, 0x4c, 0x24, 0x08}},  // or qword ptr [rsp + 8], r9
    {Form::AluStore, 1, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x09, 0x4d, 0x00}},  // or qword ptr [r13], r9
    {Form::AluStore, 1, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x09, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // or qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 1, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x09, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // or qword ptr [rbp + 74565], r9
    {Form::AluLoad, 2, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x43, 0x08}},  // adc rax, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x4b, 0x08}},  // adc rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x53, 0x08}},  // adc rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x5b, 0x08}},  // adc rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x63, 0x08}},  // adc rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x6b, 0x08}},  // adc rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x73, 0x08}},  // adc rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x13, 0x7b, 0x08}},  // adc rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x43, 0x08}},  // adc r8, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x4b, 0x08}},  // adc r9, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x53, 0x08}},  // adc r10, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x5b, 0x08}},  // adc r11, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x63, 0x08}},  // adc r12, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x6b, 0x08}},  // adc r13, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x73, 0x08}},  // adc r14, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x13, 0x7b, 0x08}},  // adc r15, qword ptr [rbx + 8]
    {Form::AluLoad, 2, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x13, 0x10}},  // adc rdx, qword ptr [rax]
    {Form::AluLoad, 2, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x13, 0x54, 0x24, 0x08}},  // adc rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 2, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x13, 0x55, 0x00}},  // adc rdx, qword ptr [r13]
    {Form::AluLoad, 2, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x13, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // adc rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 2, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x13, 0x95, 0x45, 0x23, 0x01, 0x00}},  // adc rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 2, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x13, 0x08}},  // adc r9, qword ptr [rax]
    {Form::AluLoad, 2, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x13, 0x4c, 0x24, 0x08}},  // adc r9, qword ptr [rsp + 8]
    {Form::AluLoad, 2, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x13, 0x4d, 0x00}},  // adc r9, qword ptr [r13]
    {Form::AluLoad, 2, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x13, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // adc r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 2, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x13, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // adc r9, qword ptr [rbp + 74565]
    {Form::AluStore, 2, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x43, 0x08}},  // adc qword ptr [rbx + 8], rax
    {Form::AluStore, 2, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x4b, 0x08}},  // adc qword ptr [rbx + 8], rcx
    {Form::AluStore, 2, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x53, 0x08}},  // adc qword ptr [rbx + 8], rdx
    {Form::AluStore, 2, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x5b, 0x08}},  // adc qword ptr [rbx + 8], rbx
    {Form::AluStore, 2, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x63, 0x08}},  // adc qword ptr [rbx + 8], rsp
    {Form::AluStore, 2, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x6b, 0x08}},  // adc qword ptr [rbx + 8], rbp
    {Form::AluStore, 2, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x73, 0x08}},  // adc qword ptr [rbx + 8], rsi
    {Form::AluStore, 2, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x11, 0x7b, 0x08}},  // adc qword ptr [rbx + 8], rdi
    {Form::AluStore, 2, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x43, 0x08}},  // adc qword ptr [rbx + 8], r8
    {Form::AluStore, 2, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x4b, 0x08}},  // adc qword ptr [rbx + 8], r9
    {Form::AluStore, 2, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x53, 0x08}},  // adc qword ptr [rbx + 8], r10
    {Form::AluStore, 2, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x5b, 0x08}},  // adc qword ptr [rbx + 8], r11
    {Form::AluStore, 2, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x63, 0x08}},  // adc qword ptr [rbx + 8], r12
    {Form::AluStore, 2, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x6b, 0x08}},  // adc qword ptr [rbx + 8], r13
    {Form::AluStore, 2, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x73, 0x08}},  // adc qword ptr [rbx + 8], r14
    {Form::AluStore, 2, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x11, 0x7b, 0x08}},  // adc qword ptr [rbx + 8], r15
    {Form::AluStore, 2, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x11, 0x10}},  // adc qword ptr [rax], rdx
    {Form::AluStore, 2, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x11, 0x54, 0x24, 0x08}},  // adc qword ptr [rsp + 8], rdx
    {Form::AluStore, 2, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x11, 0x55, 0x00}},  // adc qword ptr [r13], rdx
    {Form::AluStore, 2, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x11, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // adc qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 2, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x11, 0x95, 0x45, 0x23, 0x01, 0x00}},  // adc qword ptr [rbp + 74565], rdx
    {Form::AluStore, 2, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x11, 0x08}},  // adc qword ptr [rax], r9
    {Form::AluStore, 2, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x11, 0x4c, 0x24, 0x08}},  // adc qword ptr [rsp + 8], r9
    {Form::AluStore, 2, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x11, 0x4d, 0x00}},  // adc qword ptr [r13], r9
    {Form::AluStore, 2, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x11, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // adc qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 2, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x11, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // adc qword ptr [rbp + 74565], r9
    {Form::AluLoad, 3, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x43, 0x08}},  // sbb rax, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x4b, 0x08}},  // sbb rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x53, 0x08}},  // sbb rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x5b, 0x08}},  // sbb rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x63, 0x08}},  // sbb rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x6b, 0x08}},  // sbb rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x73, 0x08}},  // sbb rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x1b, 0x7b, 0x08}},  // sbb rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x43, 0x08}},  // sbb r8, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x4b, 0x08}},  // sbb r9, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x53, 0x08}},  // sbb r10, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x5b, 0x08}},  // sbb r11, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x63, 0x08}},  // sbb r12, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x6b, 0x08}},  // sbb r13, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x73, 0x08}},  // sbb r14, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x1b, 0x7b, 0x08}},  // sbb r15, qword ptr [rbx + 8]
    {Form::AluLoad, 3, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x1b, 0x10}},  // sbb rdx, qword ptr [rax]
    {Form::AluLoad, 3, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x1b, 0x54, 0x24, 0x08}},  // sbb rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 3, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x1b, 0x55, 0x00}},  // sbb rdx, qword ptr [r13]
    {Form::AluLoad, 3, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x1b, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sbb rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 3, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x1b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // sbb rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 3, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x1b, 0x08}},  // sbb r9, qword ptr [rax]
    {Form::AluLoad, 3, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x1b, 0x4c, 0x24, 0x08}},  // sbb r9, qword ptr [rsp + 8]
    {Form::AluLoad, 3, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x1b, 0x4d, 0x00}},  // sbb r9, qword ptr [r13]
    {Form::AluLoad, 3, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x1b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sbb r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 3, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x1b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // sbb r9, qword ptr [rbp + 74565]
    {Form::AluStore, 3, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x43, 0x08}},  // sbb qword ptr [rbx + 8], rax
    {Form::AluStore, 3, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x4b, 0x08}},  // sbb qword ptr [rbx + 8], rcx
    {Form::AluStore, 3, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x53, 0x08}},  // sbb qword ptr [rbx + 8], rdx
    {Form::AluStore, 3, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x5b, 0x08}},  // sbb qword ptr [rbx + 8], rbx
    {Form::AluStore, 3, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x63, 0x08}},  // sbb qword ptr [rbx + 8], rsp
    {Form::AluStore, 3, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x6b, 0x08}},  // sbb qword ptr [rbx + 8], rbp
    {Form::AluStore, 3, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x73, 0x08}},  // sbb qword ptr [rbx + 8], rsi
    {Form::AluStore, 3, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x19, 0x7b, 0x08}},  // sbb qword ptr [rbx + 8], rdi
    {Form::AluStore, 3, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x43, 0x08}},  // sbb qword ptr [rbx + 8], r8
    {Form::AluStore, 3, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x4b, 0x08}},  // sbb qword ptr [rbx + 8], r9
    {Form::AluStore, 3, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x53, 0x08}},  // sbb qword ptr [rbx + 8], r10
    {Form::AluStore, 3, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x5b, 0x08}},  // sbb qword ptr [rbx + 8], r11
    {Form::AluStore, 3, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x63, 0x08}},  // sbb qword ptr [rbx + 8], r12
    {Form::AluStore, 3, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x6b, 0x08}},  // sbb qword ptr [rbx + 8], r13
    {Form::AluStore, 3, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x73, 0x08}},  // sbb qword ptr [rbx + 8], r14
    {Form::AluStore, 3, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x19, 0x7b, 0x08}},  // sbb qword ptr [rbx + 8], r15
    {Form::AluStore, 3, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x19, 0x10}},  // sbb qword ptr [rax], rdx
    {Form::AluStore, 3, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x19, 0x54, 0x24, 0x08}},  // sbb qword ptr [rsp + 8], rdx
    {Form::AluStore, 3, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x19, 0x55, 0x00}},  // sbb qword ptr [r13], rdx
    {Form::AluStore, 3, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x19, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sbb qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 3, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x19, 0x95, 0x45, 0x23, 0x01, 0x00}},  // sbb qword ptr [rbp + 74565], rdx
    {Form::AluStore, 3, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x19, 0x08}},  // sbb qword ptr [rax], r9
    {Form::AluStore, 3, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x19, 0x4c, 0x24, 0x08}},  // sbb qword ptr [rsp + 8], r9
    {Form::AluStore, 3, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x19, 0x4d, 0x00}},  // sbb qword ptr [r13], r9
    {Form::AluStore, 3, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x19, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sbb qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 3, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x19, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // sbb qword ptr [rbp + 74565], r9
    {Form::AluLoad, 4, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x43, 0x08}},  // and rax, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x4b, 0x08}},  // and rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x53, 0x08}},  // and rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x5b, 0x08}},  // and rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x63, 0x08}},  // and rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x6b, 0x08}},  // and rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x73, 0x08}},  // and rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x23, 0x7b, 0x08}},  // and rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x43, 0x08}},  // and r8, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x4b, 0x08}},  // and r9, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x53, 0x08}},  // and r10, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x5b, 0x08}},  // and r11, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x63, 0x08}},  // and r12, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x6b, 0x08}},  // and r13, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x73, 0x08}},  // and r14, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x23, 0x7b, 0x08}},  // and r15, qword ptr [rbx + 8]
    {Form::AluLoad, 4, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x23, 0x10}},  // and rdx, qword ptr [rax]
    {Form::AluLoad, 4, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x23, 0x54, 0x24, 0x08}},  // and rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 4, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x23, 0x55, 0x00}},  // and rdx, qword ptr [r13]
    {Form::AluLoad, 4, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x23, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // and rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 4, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x23, 0x95, 0x45, 0x23, 0x01, 0x00}},  // and rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 4, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x23, 0x08}},  // and r9, qword ptr [rax]
    {Form::AluLoad, 4, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x23, 0x4c, 0x24, 0x08}},  // and r9, qword ptr [rsp + 8]
    {Form::AluLoad, 4, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x23, 0x4d, 0x00}},  // and r9, qword ptr [r13]
    {Form::AluLoad, 4, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x23, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // and r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 4, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x23, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // and r9, qword ptr [rbp + 74565]
    {Form::AluStore, 4, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x43, 0x08}},  // and qword ptr [rbx + 8], rax
    {Form::AluStore, 4, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x4b, 0x08}},  // and qword ptr [rbx + 8], rcx
    {Form::AluStore, 4, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x53, 0x08}},  // and qword ptr [rbx + 8], rdx
    {Form::AluStore, 4, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x5b, 0x08}},  // and qword ptr [rbx + 8], rbx
    {Form::AluStore, 4, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x63, 0x08}},  // and qword ptr [rbx + 8], rsp
    {Form::AluStore, 4, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x6b, 0x08}},  // and qword ptr [rbx + 8], rbp
    {Form::AluStore, 4, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x73, 0x08}},  // and qword ptr [rbx + 8], rsi
    {Form::AluStore, 4, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x21, 0x7b, 0x08}},  // and qword ptr [rbx + 8], rdi
    {Form::AluStore, 4, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x43, 0x08}},  // and qword ptr [rbx + 8], r8
    {Form::AluStore, 4, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x4b, 0x08}},  // and qword ptr [rbx + 8], r9
    {Form::AluStore, 4, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x53, 0x08}},  // and qword ptr [rbx + 8], r10
    {Form::AluStore, 4, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x5b, 0x08}},  // and qword ptr [rbx + 8], r11
    {Form::AluStore, 4, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x63, 0x08}},  // and qword ptr [rbx + 8], r12
    {Form::AluStore, 4, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x6b, 0x08}},  // and qword ptr [rbx + 8], r13
    {Form::AluStore, 4, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x73, 0x08}},  // and qword ptr [rbx + 8], r14
    {Form::AluStore, 4, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x21, 0x7b, 0x08}},  // and qword ptr [rbx + 8], r15
    {Form::AluStore, 4, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x21, 0x10}},  // and qword ptr [rax], rdx
    {Form::AluStore, 4, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x21, 0x54, 0x24, 0x08}},  // and qword ptr [rsp + 8], rdx
    {Form::AluStore, 4, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x21, 0x55, 0x00}},  // and qword ptr [r13], rdx
    {Form::AluStore, 4, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x21, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // and qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 4, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x21, 0x95, 0x45, 0x23, 0x01, 0x00}},  // and qword ptr [rbp + 74565], rdx
    {Form::AluStore, 4, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x21, 0x08}},  // and qword ptr [rax], r9
    {Form::AluStore, 4, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x21, 0x4c, 0x24, 0x08}},  // and qword ptr [rsp + 8], r9
    {Form::AluStore, 4, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x21, 0x4d, 0x00}},  // and qword ptr [r13], r9
    {Form::AluStore, 4, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x21, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // and qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 4, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x21, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // and qword ptr [rbp + 74565], r9
    {Form::AluLoad, 5, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x43, 0x08}},  // sub rax, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x4b, 0x08}},  // sub rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x53, 0x08}},  // sub rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x5b, 0x08}},  // sub rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x63, 0x08}},  // sub rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x6b, 0x08}},  // sub rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x73, 0x08}},  // sub rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x2b, 0x7b, 0x08}},  // sub rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x43, 0x08}},  // sub r8, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x4b, 0x08}},  // sub r9, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x53, 0x08}},  // sub r10, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x5b, 0x08}},  // sub r11, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x63, 0x08}},  // sub r12, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x6b, 0x08}},  // sub r13, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x73, 0x08}},  // sub r14, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x2b, 0x7b, 0x08}},  // sub r15, qword ptr [rbx + 8]
    {Form::AluLoad, 5, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x2b, 0x10}},  // sub rdx, qword ptr [rax]
    {Form::AluLoad, 5, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x2b, 0x54, 0x24, 0x08}},  // sub rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 5, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x2b, 0x55, 0x00}},  // sub rdx, qword ptr [r13]
    {Form::AluLoad, 5, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x2b, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sub rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 5, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x2b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // sub rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 5, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x2b, 0x08}},  // sub r9, qword ptr [rax]
    {Form::AluLoad, 5, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x2b, 0x4c, 0x24, 0x08}},  // sub r9, qword ptr [rsp + 8]
    {Form::AluLoad, 5, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x2b, 0x4d, 0x00}},  // sub r9, qword ptr [r13]
    {Form::AluLoad, 5, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x2b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sub r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 5, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x2b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // sub r9, qword ptr [rbp + 74565]
    {Form::AluStore, 5, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x43, 0x08}},  // sub qword ptr [rbx + 8], rax
    {Form::AluStore, 5, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x4b, 0x08}},  // sub qword ptr [rbx + 8], rcx
    {Form::AluStore, 5, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x53, 0x08}},  // sub qword ptr [rbx + 8], rdx
    {Form::AluStore, 5, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x5b, 0x08}},  // sub qword ptr [rbx + 8], rbx
    {Form::AluStore, 5, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x63, 0x08}},  // sub qword ptr [rbx + 8], rsp
    {Form::AluStore, 5, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x6b, 0x08}},  // sub qword ptr [rbx + 8], rbp
    {Form::AluStore, 5, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x73, 0x08}},  // sub qword ptr [rbx + 8], rsi
    {Form::AluStore, 5, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x29, 0x7b, 0x08}},  // sub qword ptr [rbx + 8], rdi
    {Form::AluStore, 5, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x43, 0x08}},  // sub qword ptr [rbx + 8], r8
    {Form::AluStore, 5, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x4b, 0x08}},  // sub qword ptr [rbx + 8], r9
    {Form::AluStore, 5, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x53, 0x08}},  // sub qword ptr [rbx + 8], r10
    {Form::AluStore, 5, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x5b, 0x08}},  // sub qword ptr [rbx + 8], r11
    {Form::AluStore, 5, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x63, 0x08}},  // sub qword ptr [rbx + 8], r12
    {Form::AluStore, 5, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x6b, 0x08}},  // sub qword ptr [rbx + 8], r13
    {Form::AluStore, 5, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x73, 0x08}},  // sub qword ptr [rbx + 8], r14
    {Form::AluStore, 5, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x29, 0x7b, 0x08}},  // sub qword ptr [rbx + 8], r15
    {Form::AluStore, 5, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x29, 0x10}},  // sub qword ptr [rax], rdx
    {Form::AluStore, 5, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x29, 0x54, 0x24, 0x08}},  // sub qword ptr [rsp + 8], rdx
    {Form::AluStore, 5, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x29, 0x55, 0x00}},  // sub qword ptr [r13], rdx
    {Form::AluStore, 5, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x29, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sub qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 5, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x29, 0x95, 0x45, 0x23, 0x01, 0x00}},  // sub qword ptr [rbp + 74565], rdx
    {Form::AluStore, 5, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x29, 0x08}},  // sub qword ptr [rax], r9
    {Form::AluStore, 5, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x29, 0x4c, 0x24, 0x08}},  // sub qword ptr [rsp + 8], r9
    {Form::AluStore, 5, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x29, 0x4d, 0x00}},  // sub qword ptr [r13], r9
    {Form::AluStore, 5, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x29, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sub qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 5, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x29, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // sub qword ptr [rbp + 74565], r9
    {Form::AluLoad, 6, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x43, 0x08}},  // xor rax, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x4b, 0x08}},  // xor rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x53, 0x08}},  // xor rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x5b, 0x08}},  // xor rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x63, 0x08}},  // xor rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x6b, 0x08}},  // xor rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x73, 0x08}},  // xor rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x33, 0x7b, 0x08}},  // xor rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x43, 0x08}},  // xor r8, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x4b, 0x08}},  // xor r9, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x53, 0x08}},  // xor r10, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x5b, 0x08}},  // xor r11, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x63, 0x08}},  // xor r12, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x6b, 0x08}},  // xor r13, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x73, 0x08}},  // xor r14, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x33, 0x7b, 0x08}},  // xor r15, qword ptr [rbx + 8]
    {Form::AluLoad, 6, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x33, 0x10}},  // xor rdx, qword ptr [rax]
    {Form::AluLoad, 6, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x33, 0x54, 0x24, 0x08}},  // xor rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 6, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x33, 0x55, 0x00}},  // xor rdx, qword ptr [r13]
    {Form::AluLoad, 6, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x33, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xor rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 6, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x33, 0x95, 0x45, 0x23, 0x01, 0x00}},  // xor rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 6, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x33, 0x08}},  // xor r9, qword ptr [rax]
    {Form::AluLoad, 6, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x33, 0x4c, 0x24, 0x08}},  // xor r9, qword ptr [rsp + 8]
    {Form::AluLoad, 6, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x33, 0x4d, 0x00}},  // xor r9, qword ptr [r13]
    {Form::AluLoad, 6, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x33, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xor r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 6, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x33, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // xor r9, qword ptr [rbp + 74565]
    {Form::AluStore, 6, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x43, 0x08}},  // xor qword ptr [rbx + 8], rax
    {Form::AluStore, 6, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x4b, 0x08}},  // xor qword ptr [rbx + 8], rcx
    {Form::AluStore, 6, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x53, 0x08}},  // xor qword ptr [rbx + 8], rdx
    {Form::AluStore, 6, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x5b, 0x08}},  // xor qword ptr [rbx + 8], rbx
    {Form::AluStore, 6, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x63, 0x08}},  // xor qword ptr [rbx + 8], rsp
    {Form::AluStore, 6, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x6b, 0x08}},  // xor qword ptr [rbx + 8], rbp
    {Form::AluStore, 6, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x73, 0x08}},  // xor qword ptr [rbx + 8], rsi
    {Form::AluStore, 6, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x31, 0x7b, 0x08}},  // xor qword ptr [rbx + 8], rdi
    {Form::AluStore, 6, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x43, 0x08}},  // xor qword ptr [rbx + 8], r8
    {Form::AluStore, 6, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x4b, 0x08}},  // xor qword ptr [rbx + 8], r9
    {Form::AluStore, 6, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x53, 0x08}},  // xor qword ptr [rbx + 8], r10
    {Form::AluStore, 6, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x5b, 0x08}},  // xor qword ptr [rbx + 8], r11
    {Form::AluStore, 6, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x63, 0x08}},  // xor qword ptr [rbx + 8], r12
    {Form::AluStore, 6, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x6b, 0x08}},  // xor qword ptr [rbx + 8], r13
    {Form::AluStore, 6, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x73, 0x08}},  // xor qword ptr [rbx + 8], r14
    {Form::AluStore, 6, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x31, 0x7b, 0x08}},  // xor qword ptr [rbx + 8], r15
    {Form::AluStore, 6, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x31, 0x10}},  // xor qword ptr [rax], rdx
    {Form::AluStore, 6, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x31, 0x54, 0x24, 0x08}},  // xor qword ptr [rsp + 8], rdx
    {Form::AluStore, 6, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x31, 0x55, 0x00}},  // xor qword ptr [r13], rdx
    {Form::AluStore, 6, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x31, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xor qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 6, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x31, 0x95, 0x45, 0x23, 0x01, 0x00}},  // xor qword ptr [rbp + 74565], rdx
    {Form::AluStore, 6, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x31, 0x08}},  // xor qword ptr [rax], r9
    {Form::AluStore, 6, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x31, 0x4c, 0x24, 0x08}},  // xor qword ptr [rsp + 8], r9
    {Form::AluStore, 6, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x31, 0x4d, 0x00}},  // xor qword ptr [r13], r9
    {Form::AluStore, 6, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x31, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xor qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 6, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x31, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // xor qword ptr [rbp + 74565], r9
    {Form::AluLoad, 7, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x43, 0x08}},  // cmp rax, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x4b, 0x08}},  // cmp rcx, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x53, 0x08}},  // cmp rdx, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x5b, 0x08}},  // cmp rbx, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x63, 0x08}},  // cmp rsp, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x6b, 0x08}},  // cmp rbp, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x73, 0x08}},  // cmp rsi, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x3b, 0x7b, 0x08}},  // cmp rdi, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x43, 0x08}},  // cmp r8, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x4b, 0x08}},  // cmp r9, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x53, 0x08}},  // cmp r10, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x5b, 0x08}},  // cmp r11, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x63, 0x08}},  // cmp r12, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x6b, 0x08}},  // cmp r13, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x73, 0x08}},  // cmp r14, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x3b, 0x7b, 0x08}},  // cmp r15, qword ptr [rbx + 8]
    {Form::AluLoad, 7, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x3b, 0x10}},  // cmp rdx, qword ptr [rax]
    {Form::AluLoad, 7, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x3b, 0x54, 0x24, 0x08}},  // cmp rdx, qword ptr [rsp + 8]
    {Form::AluLoad, 7, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x3b, 0x55, 0x00}},  // cmp rdx, qword ptr [r13]
    {Form::AluLoad, 7, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x3b, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // cmp rdx, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 7, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x3b, 0x95, 0x45, 0x23, 0x01, 0x00}},  // cmp rdx, qword ptr [rbp + 74565]
    {Form::AluLoad, 7, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x3b, 0x08}},  // cmp r9, qword ptr [rax]
    {Form::AluLoad, 7, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x3b, 0x4c, 0x24, 0x08}},  // cmp r9, qword ptr [rsp + 8]
    {Form::AluLoad, 7, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x3b, 0x4d, 0x00}},  // cmp r9, qword ptr [r13]
    {Form::AluLoad, 7, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x3b, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // cmp r9, qword ptr [r12 + r9*8 - 4096]
    {Form::AluLoad, 7, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x3b, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // cmp r9, qword ptr [rbp + 74565]
    {Form::AluStore, 7, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x43, 0x08}},  // cmp qword ptr [rbx + 8], rax
    {Form::AluStore, 7, 1, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x4b, 0x08}},  // cmp qword ptr [rbx + 8], rcx
    {Form::AluStore, 7, 2, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x53, 0x08}},  // cmp qword ptr [rbx + 8], rdx
    {Form::AluStore, 7, 3, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x5b, 0x08}},  // cmp qword ptr [rbx + 8], rbx
    {Form::AluStore, 7, 4, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x63, 0x08}},  // cmp qword ptr [rbx + 8], rsp
    {Form::AluStore, 7, 5, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x6b, 0x08}},  // cmp qword ptr [rbx + 8], rbp
    {Form::AluStore, 7, 6, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x73, 0x08}},  // cmp qword ptr [rbx + 8], rsi
    {Form::AluStore, 7, 7, 0, 3, 255, 1, 8, 0, 4, {0x48, 0x39, 0x7b, 0x08}},  // cmp qword ptr [rbx + 8], rdi
    {Form::AluStore, 7, 8, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x43, 0x08}},  // cmp qword ptr [rbx + 8], r8
    {Form::AluStore, 7, 9, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x4b, 0x08}},  // cmp qword ptr [rbx + 8], r9
    {Form::AluStore, 7, 10, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x53, 0x08}},  // cmp qword ptr [rbx + 8], r10
    {Form::AluStore, 7, 11, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x5b, 0x08}},  // cmp qword ptr [rbx + 8], r11
    {Form::AluStore, 7, 12, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x63, 0x08}},  // cmp qword ptr [rbx + 8], r12
    {Form::AluStore, 7, 13, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x6b, 0x08}},  // cmp qword ptr [rbx + 8], r13
    {Form::AluStore, 7, 14, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x73, 0x08}},  // cmp qword ptr [rbx + 8], r14
    {Form::AluStore, 7, 15, 0, 3, 255, 1, 8, 0, 4, {0x4c, 0x39, 0x7b, 0x08}},  // cmp qword ptr [rbx + 8], r15
    {Form::AluStore, 7, 2, 0, 0, 255, 1, 0, 0, 3, {0x48, 0x39, 0x10}},  // cmp qword ptr [rax], rdx
    {Form::AluStore, 7, 2, 0, 4, 255, 1, 8, 0, 5, {0x48, 0x39, 0x54, 0x24, 0x08}},  // cmp qword ptr [rsp + 8], rdx
    {Form::AluStore, 7, 2, 0, 13, 255, 1, 0, 0, 4, {0x49, 0x39, 0x55, 0x00}},  // cmp qword ptr [r13], rdx
    {Form::AluStore, 7, 2, 0, 12, 9, 8, -4096, 0, 8, {0x4b, 0x39, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // cmp qword ptr [r12 + r9*8 - 4096], rdx
    {Form::AluStore, 7, 2, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0x39, 0x95, 0x45, 0x23, 0x01, 0x00}},  // cmp qword ptr [rbp + 74565], rdx
    {Form::AluStore, 7, 9, 0, 0, 255, 1, 0, 0, 3, {0x4c, 0x39, 0x08}},  // cmp qword ptr [rax], r9
    {Form::AluStore, 7, 9, 0, 4, 255, 1, 8, 0, 5, {0x4c, 0x39, 0x4c, 0x24, 0x08}},  // cmp qword ptr [rsp + 8], r9
    {Form::AluStore, 7, 9, 0, 13, 255, 1, 0, 0, 4, {0x4d, 0x39, 0x4d, 0x00}},  // cmp qword ptr [r13], r9
    {Form::AluStore, 7, 9, 0, 12, 9, 8, -4096, 0, 8, {0x4f, 0x39, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // cmp qword ptr [r12 + r9*8 - 4096], r9
    {Form::AluStore, 7, 9, 0, 5, 255, 1, 74565, 0, 7, {0x4c, 0x39, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // cmp qword ptr [rbp + 74565], r9
    {Form::StoreImm32, 0, 0, 0, 0, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax], -7
    {Form::IncMem, 0, 0, 0, 0, 255, 1, 0, 0, 3, {0x48, 0xff, 0x00}},  // inc qword ptr [rax]
    {Form::StoreImm32, 0, 0, 0, 0, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x40, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + 8], -7
    {Form::IncMem, 0, 0, 0, 0, 255, 1, 8, 0, 4, {0x48, 0xff, 0x40, 0x08}},  // inc qword ptr [rax + 8]
    {Form::StoreImm32, 0, 0, 0, 0, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x40, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax - 128], -7
    {Form::IncMem, 0, 0, 0, 0, 255, 1, -128, 0, 4, {0x48, 0xff, 0x40, 0x80}},  // inc qword ptr [rax - 128]
    {Form::StoreImm32, 0, 0, 0, 0, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x80, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + 74565], -7
    {Form::IncMem, 0, 0, 0, 0, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x80, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rax + 74565]
    {Form::StoreImm32, 0, 0, 0, 1, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x01, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rcx], -7
    {Form::IncMem, 0, 0, 0, 1, 255, 1, 0, 0, 3, {0x48, 0xff, 0x01}},  // inc qword ptr [rcx]
    {Form::StoreImm32, 0, 0, 0, 1, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x41, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rcx + 8], -7
    {Form::IncMem, 0, 0, 0, 1, 255, 1, 8, 0, 4, {0x48, 0xff, 0x41, 0x08}},  // inc qword ptr [rcx + 8]
    {Form::StoreImm32, 0, 0, 0, 1, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x41, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rcx - 128], -7
    {Form::IncMem, 0, 0, 0, 1, 255, 1, -128, 0, 4, {0x48, 0xff, 0x41, 0x80}},  // inc qword ptr [rcx - 128]
    {Form::StoreImm32, 0, 0, 0, 1, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x81, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rcx + 74565], -7
    {Form::IncMem, 0, 0, 0, 1, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x81, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rcx + 74565]
    {Form::StoreImm32, 0, 0, 0, 2, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x02, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdx], -7
    {Form::IncMem, 0, 0, 0, 2, 255, 1, 0, 0, 3, {0x48, 0xff, 0x02}},  // inc qword ptr [rdx]
    {Form::StoreImm32, 0, 0, 0, 2, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x42, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdx + 8], -7
    {Form::IncMem, 0, 0, 0, 2, 255, 1, 8, 0, 4, {0x48, 0xff, 0x42, 0x08}},  // inc qword ptr [rdx + 8]
    {Form::StoreImm32, 0, 0, 0, 2, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x42, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdx - 128], -7
    {Form::IncMem, 0, 0, 0, 2, 255, 1, -128, 0, 4, {0x48, 0xff, 0x42, 0x80}},  // inc qword ptr [rdx - 128]
    {Form::StoreImm32, 0, 0, 0, 2, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x82, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdx + 74565], -7
    {Form::IncMem, 0, 0, 0, 2, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x82, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rdx + 74565]
    {Form::StoreImm32, 0, 0, 0, 3, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x03, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbx], -7
    {Form::IncMem, 0, 0, 0, 3, 255, 1, 0, 0, 3, {0x48, 0xff, 0x03}},  // inc qword ptr [rbx]
    {Form::StoreImm32, 0, 0, 0, 3, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x43, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbx + 8], -7
    {Form::IncMem, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x48, 0xff, 0x43, 0x08}},  // inc qword ptr [rbx + 8]
    {Form::StoreImm32, 0, 0, 0, 3, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x43, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbx - 128], -7
    {Form::IncMem, 0, 0, 0, 3, 255, 1, -128, 0, 4, {0x48, 0xff, 0x43, 0x80}},  // inc qword ptr [rbx - 128]
    {Form::StoreImm32, 0, 0, 0, 3, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x83, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbx + 74565], -7
    {Form::IncMem, 0, 0, 0, 3, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x83, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rbx + 74565]
    {Form::StoreImm32, 0, 0, 0, 4, 255, 1, 0, -7, 8, {0x48, 0xc7, 0x04, 0x24, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp], -7
    {Form::IncMem, 0, 0, 0, 4, 255, 1, 0, 0, 4, {0x48, 0xff, 0x04, 0x24}},  // inc qword ptr [rsp]
    {Form::StoreImm32, 0, 0, 0, 4, 255, 1, 8, -7, 9, {0x48, 0xc7, 0x44, 0x24, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp + 8], -7
    {Form::IncMem, 0, 0, 0, 4, 255, 1, 8, 0, 5, {0x48, 0xff, 0x44, 0x24, 0x08}},  // inc qword ptr [rsp + 8]
    {Form::StoreImm32, 0, 0, 0, 4, 255, 1, -128, -7, 9, {0x48, 0xc7, 0x44, 0x24, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp - 128], -7
    {Form::IncMem, 0, 0, 0, 4, 255, 1, -128, 0, 5, {0x48, 0xff, 0x44, 0x24, 0x80}},  // inc qword ptr [rsp - 128]
    {Form::StoreImm32, 0, 0, 0, 4, 255, 1, 74565, -7, 12, {0x48, 0xc7, 0x84, 0x24, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp + 74565], -7
    {Form::IncMem, 0, 0, 0, 4, 255, 1, 74565, 0, 8, {0x48, 0xff, 0x84, 0x24, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rsp + 74565]
    {Form::StoreImm32, 0, 0, 0, 5, 255, 1, 0, -7, 8, {0x48, 0xc7, 0x45, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbp], -7
    {Form::IncMem, 0, 0, 0, 5, 255, 1, 0, 0, 4, {0x48, 0xff, 0x45, 0x00}},  // inc qword ptr [rbp]
    {Form::StoreImm32, 0, 0, 0, 5, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x45, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbp + 8], -7
    {Form::IncMem, 0, 0, 0, 5, 255, 1, 8, 0, 4, {0x48, 0xff, 0x45, 0x08}},  // inc qword ptr [rbp + 8]
    {Form::StoreImm32, 0, 0, 0, 5, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x45, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbp - 128], -7
    {Form::IncMem, 0, 0, 0, 5, 255, 1, -128, 0, 4, {0x48, 0xff, 0x45, 0x80}},  // inc qword ptr [rbp - 128]
    {Form::StoreImm32, 0, 0, 0, 5, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x85, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbp + 74565], -7
    {Form::IncMem, 0, 0, 0, 5, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x85, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rbp + 74565]
    {Form::StoreImm32, 0, 0, 0, 6, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x06, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsi], -7
    {Form::IncMem, 0, 0, 0, 6, 255, 1, 0, 0, 3, {0x48, 0xff, 0x06}},  // inc qword ptr [rsi]
    {Form::StoreImm32, 0, 0, 0, 6, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x46, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsi + 8], -7
    {Form::IncMem, 0, 0, 0, 6, 255, 1, 8, 0, 4, {0x48, 0xff, 0x46, 0x08}},  // inc qword ptr [rsi + 8]
    {Form::StoreImm32, 0, 0, 0, 6, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x46, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsi - 128], -7
    {Form::IncMem, 0, 0, 0, 6, 255, 1, -128, 0, 4, {0x48, 0xff, 0x46, 0x80}},  // inc qword ptr [rsi - 128]
    {Form::StoreImm32, 0, 0, 0, 6, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x86, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsi + 74565], -7
    {Form::IncMem, 0, 0, 0, 6, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x86, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rsi + 74565]
    {Form::StoreImm32, 0, 0, 0, 7, 255, 1, 0, -7, 7, {0x48, 0xc7, 0x07, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdi], -7
    {Form::IncMem, 0, 0, 0, 7, 255, 1, 0, 0, 3, {0x48, 0xff, 0x07}},  // inc qword ptr [rdi]
    {Form::StoreImm32, 0, 0, 0, 7, 255, 1, 8, -7, 8, {0x48, 0xc7, 0x47, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdi + 8], -7
    {Form::IncMem, 0, 0, 0, 7, 255, 1, 8, 0, 4, {0x48, 0xff, 0x47, 0x08}},  // inc qword ptr [rdi + 8]
    {Form::StoreImm32, 0, 0, 0, 7, 255, 1, -128, -7, 8, {0x48, 0xc7, 0x47, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdi - 128], -7
    {Form::IncMem, 0, 0, 0, 7, 255, 1, -128, 0, 4, {0x48, 0xff, 0x47, 0x80}},  // inc qword ptr [rdi - 128]
    {Form::StoreImm32, 0, 0, 0, 7, 255, 1, 74565, -7, 11, {0x48, 0xc7, 0x87, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rdi + 74565], -7
    {Form::IncMem, 0, 0, 0, 7, 255, 1, 74565, 0, 7, {0x48, 0xff, 0x87, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [rdi + 74565]
    {Form::StoreImm32, 0, 0, 0, 8, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r8], -7
    {Form::IncMem, 0, 0, 0, 8, 255, 1, 0, 0, 3, {0x49, 0xff, 0x00}},  // inc qword ptr [r8]
    {Form::StoreImm32, 0, 0, 0, 8, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x40, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r8 + 8], -7
    {Form::IncMem, 0, 0, 0, 8, 255, 1, 8, 0, 4, {0x49, 0xff, 0x40, 0x08}},  // inc qword ptr [r8 + 8]
    {Form::StoreImm32, 0, 0, 0, 8, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x40, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r8 - 128], -7
    {Form::IncMem, 0, 0, 0, 8, 255, 1, -128, 0, 4, {0x49, 0xff, 0x40, 0x80}},  // inc qword ptr [r8 - 128]
    {Form::StoreImm32, 0, 0, 0, 8, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x80, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r8 + 74565], -7
    {Form::IncMem, 0, 0, 0, 8, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x80, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r8 + 74565]
    {Form::StoreImm32, 0, 0, 0, 9, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x01, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r9], -7
    {Form::IncMem, 0, 0, 0, 9, 255, 1, 0, 0, 3, {0x49, 0xff, 0x01}},  // inc qword ptr [r9]
    {Form::StoreImm32, 0, 0, 0, 9, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x41, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r9 + 8], -7
    {Form::IncMem, 0, 0, 0, 9, 255, 1, 8, 0, 4, {0x49, 0xff, 0x41, 0x08}},  // inc qword ptr [r9 + 8]
    {Form::StoreImm32, 0, 0, 0, 9, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x41, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r9 - 128], -7
    {Form::IncMem, 0, 0, 0, 9, 255, 1, -128, 0, 4, {0x49, 0xff, 0x41, 0x80}},  // inc qword ptr [r9 - 128]
    {Form::StoreImm32, 0, 0, 0, 9, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x81, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r9 + 74565], -7
    {Form::IncMem, 0, 0, 0, 9, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x81, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r9 + 74565]
    {Form::StoreImm32, 0, 0, 0, 10, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x02, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r10], -7
    {Form::IncMem, 0, 0, 0, 10, 255, 1, 0, 0, 3, {0x49, 0xff, 0x02}},  // inc qword ptr [r10]
    {Form::StoreImm32, 0, 0, 0, 10, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x42, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r10 + 8], -7
    {Form::IncMem, 0, 0, 0, 10, 255, 1, 8, 0, 4, {0x49, 0xff, 0x42, 0x08}},  // inc qword ptr [r10 + 8]
    {Form::StoreImm32, 0, 0, 0, 10, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x42, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r10 - 128], -7
    {Form::IncMem, 0, 0, 0, 10, 255, 1, -128, 0, 4, {0x49, 0xff, 0x42, 0x80}},  // inc qword ptr [r10 - 128]
    {Form::StoreImm32, 0, 0, 0, 10, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x82, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r10 + 74565], -7
    {Form::IncMem, 0, 0, 0, 10, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x82, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r10 + 74565]
    {Form::StoreImm32, 0, 0, 0, 11, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x03, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r11], -7
    {Form::IncMem, 0, 0, 0, 11, 255, 1, 0, 0, 3, {0x49, 0xff, 0x03}},  // inc qword ptr [r11]
    {Form::StoreImm32, 0, 0, 0, 11, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x43, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r11 + 8], -7
    {Form::IncMem, 0, 0, 0, 11, 255, 1, 8, 0, 4, {0x49, 0xff, 0x43, 0x08}},  // inc qword ptr [r11 + 8]
    {Form::StoreImm32, 0, 0, 0, 11, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x43, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r11 - 128], -7
    {Form::IncMem, 0, 0, 0, 11, 255, 1, -128, 0, 4, {0x49, 0xff, 0x43, 0x80}},  // inc qword ptr [r11 - 128]
    {Form::StoreImm32, 0, 0, 0, 11, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x83, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r11 + 74565], -7
    {Form::IncMem, 0, 0, 0, 11, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x83, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r11 + 74565]
    {Form::StoreImm32, 0, 0, 0, 12, 255, 1, 0, -7, 8, {0x49, 0xc7, 0x04, 0x24, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12], -7
    {Form::IncMem, 0, 0, 0, 12, 255, 1, 0, 0, 4, {0x49, 0xff, 0x04, 0x24}},  // inc qword ptr [r12]
    {Form::StoreImm32, 0, 0, 0, 12, 255, 1, 8, -7, 9, {0x49, 0xc7, 0x44, 0x24, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + 8], -7
    {Form::IncMem, 0, 0, 0, 12, 255, 1, 8, 0, 5, {0x49, 0xff, 0x44, 0x24, 0x08}},  // inc qword ptr [r12 + 8]
    {Form::StoreImm32, 0, 0, 0, 12, 255, 1, -128, -7, 9, {0x49, 0xc7, 0x44, 0x24, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 - 128], -7
    {Form::IncMem, 0, 0, 0, 12, 255, 1, -128, 0, 5, {0x49, 0xff, 0x44, 0x24, 0x80}},  // inc qword ptr [r12 - 128]
    {Form::StoreImm32, 0, 0, 0, 12, 255, 1, 74565, -7, 12, {0x49, 0xc7, 0x84, 0x24, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + 74565], -7
    {Form::IncMem, 0, 0, 0, 12, 255, 1, 74565, 0, 8, {0x49, 0xff, 0x84, 0x24, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r12 + 74565]
    {Form::StoreImm32, 0, 0, 0, 13, 255, 1, 0, -7, 8, {0x49, 0xc7, 0x45, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r13], -7
    {Form::IncMem, 0, 0, 0, 13, 255, 1, 0, 0, 4, {0x49, 0xff, 0x45, 0x00}},  // inc qword ptr [r13]
    {Form::StoreImm32, 0, 0, 0, 13, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x45, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r13 + 8], -7
    {Form::IncMem, 0, 0, 0, 13, 255, 1, 8, 0, 4, {0x49, 0xff, 0x45, 0x08}},  // inc qword ptr [r13 + 8]
    {Form::StoreImm32, 0, 0, 0, 13, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x45, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r13 - 128], -7
    {Form::IncMem, 0, 0, 0, 13, 255, 1, -128, 0, 4, {0x49, 0xff, 0x45, 0x80}},  // inc qword ptr [r13 - 128]
    {Form::StoreImm32, 0, 0, 0, 13, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x85, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r13 + 74565], -7
    {Form::IncMem, 0, 0, 0, 13, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x85, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r13 + 74565]
    {Form::StoreImm32, 0, 0, 0, 14, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x06, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r14], -7
    {Form::IncMem, 0, 0, 0, 14, 255, 1, 0, 0, 3, {0x49, 0xff, 0x06}},  // inc qword ptr [r14]
    {Form::StoreImm32, 0, 0, 0, 14, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x46, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r14 + 8], -7
    {Form::IncMem, 0, 0, 0, 14, 255, 1, 8, 0, 4, {0x49, 0xff, 0x46, 0x08}},  // inc qword ptr [r14 + 8]
    {Form::StoreImm32, 0, 0, 0, 14, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x46, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r14 - 128], -7
    {Form::IncMem, 0, 0, 0, 14, 255, 1, -128, 0, 4, {0x49, 0xff, 0x46, 0x80}},  // inc qword ptr [r14 - 128]
    {Form::StoreImm32, 0, 0, 0, 14, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x86, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r14 + 74565], -7
    {Form::IncMem, 0, 0, 0, 14, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x86, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r14 + 74565]
    {Form::StoreImm32, 0, 0, 0, 15, 255, 1, 0, -7, 7, {0x49, 0xc7, 0x07, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r15], -7
    {Form::IncMem, 0, 0, 0, 15, 255, 1, 0, 0, 3, {0x49, 0xff, 0x07}},  // inc qword ptr [r15]
    {Form::StoreImm32, 0, 0, 0, 15, 255, 1, 8, -7, 8, {0x49, 0xc7, 0x47, 0x08, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r15 + 8], -7
    {Form::IncMem, 0, 0, 0, 15, 255, 1, 8, 0, 4, {0x49, 0xff, 0x47, 0x08}},  // inc qword ptr [r15 + 8]
    {Form::StoreImm32, 0, 0, 0, 15, 255, 1, -128, -7, 8, {0x49, 0xc7, 0x47, 0x80, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r15 - 128], -7
    {Form::IncMem, 0, 0, 0, 15, 255, 1, -128, 0, 4, {0x49, 0xff, 0x47, 0x80}},  // inc qword ptr [r15 - 128]
    {Form::StoreImm32, 0, 0, 0, 15, 255, 1, 74565, -7, 11, {0x49, 0xc7, 0x87, 0x45, 0x23, 0x01, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r15 + 74565], -7
    {Form::IncMem, 0, 0, 0, 15, 255, 1, 74565, 0, 7, {0x49, 0xff, 0x87, 0x45, 0x23, 0x01, 0x00}},  // inc qword ptr [r15 + 74565]
    {Form::StoreImm32, 0, 0, 0, 0, 0, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xc0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rax*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 0, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xc0, 0x10}},  // inc qword ptr [rax + rax*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 1, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xc8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rcx*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 1, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xc8, 0x10}},  // inc qword ptr [rax + rcx*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 2, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xd0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rdx*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 2, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xd0, 0x10}},  // inc qword ptr [rax + rdx*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 3, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xd8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rbx*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 3, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xd8, 0x10}},  // inc qword ptr [rax + rbx*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 5, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xe8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rbp*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 5, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xe8, 0x10}},  // inc qword ptr [rax + rbp*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 6, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xf0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rsi*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 6, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xf0, 0x10}},  // inc qword ptr [rax + rsi*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 7, 8, 16, -7, 9, {0x48, 0xc7, 0x44, 0xf8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + rdi*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 7, 8, 16, 0, 5, {0x48, 0xff, 0x44, 0xf8, 0x10}},  // inc qword ptr [rax + rdi*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 8, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xc0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r8*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 8, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xc0, 0x10}},  // inc qword ptr [rax + r8*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 9, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xc8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r9*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 9, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xc8, 0x10}},  // inc qword ptr [rax + r9*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 10, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xd0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r10*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 10, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xd0, 0x10}},  // inc qword ptr [rax + r10*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 11, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xd8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r11*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 11, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xd8, 0x10}},  // inc qword ptr [rax + r11*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 12, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xe0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r12*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 12, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xe0, 0x10}},  // inc qword ptr [rax + r12*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 13, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xe8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r13*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 13, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xe8, 0x10}},  // inc qword ptr [rax + r13*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 14, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xf0, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r14*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 14, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xf0, 0x10}},  // inc qword ptr [rax + r14*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 0, 15, 8, 16, -7, 9, {0x4a, 0xc7, 0x44, 0xf8, 0x10, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rax + r15*8 + 16], -7
    {Form::IncMem, 0, 0, 0, 0, 15, 8, 16, 0, 5, {0x4a, 0xff, 0x44, 0xf8, 0x10}},  // inc qword ptr [rax + r15*8 + 16]
    {Form::StoreImm32, 0, 0, 0, 12, 13, 1, -8, -7, 9, {0x4b, 0xc7, 0x44, 0x2c, 0xf8, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + r13*1 - 8], -7
    {Form::IncMem, 0, 0, 0, 12, 13, 1, -8, 0, 5, {0x4b, 0xff, 0x44, 0x2c, 0xf8}},  // inc qword ptr [r12 + r13*1 - 8]
    {Form::StoreImm32, 0, 0, 0, 12, 13, 2, -8, -7, 9, {0x4b, 0xc7, 0x44, 0x6c, 0xf8, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + r13*2 - 8], -7
    {Form::IncMem, 0, 0, 0, 12, 13, 2, -8, 0, 5, {0x4b, 0xff, 0x44, 0x6c, 0xf8}},  // inc qword ptr [r12 + r13*2 - 8]
    {Form::StoreImm32, 0, 0, 0, 12, 13, 4, -8, -7, 9, {0x4b, 0xc7, 0x44, 0xac, 0xf8, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + r13*4 - 8], -7
    {Form::IncMem, 0, 0, 0, 12, 13, 4, -8, 0, 5, {0x4b, 0xff, 0x44, 0xac, 0xf8}},  // inc qword ptr [r12 + r13*4 - 8]
    {Form::StoreImm32, 0, 0, 0, 12, 13, 8, -8, -7, 9, {0x4b, 0xc7, 0x44, 0xec, 0xf8, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + r13*8 - 8], -7
    {Form::IncMem, 0, 0, 0, 12, 13, 8, -8, 0, 5, {0x4b, 0xff, 0x44, 0xec, 0xf8}},  // inc qword ptr [r12 + r13*8 - 8]
    {Form::StoreImm32, 0, 0, 0, 4, 0, 1, 0, -7, 8, {0x48, 0xc7, 0x04, 0x04, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp + rax*1], -7
    {Form::IncMem, 0, 0, 0, 4, 0, 1, 0, 0, 4, {0x48, 0xff, 0x04, 0x04}},  // inc qword ptr [rsp + rax*1]
    {Form::StoreImm32, 0, 0, 0, 5, 9, 4, 0, -7, 9, {0x4a, 0xc7, 0x44, 0x8d, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rbp + r9*4], -7
    {Form::IncMem, 0, 0, 0, 5, 9, 4, 0, 0, 5, {0x4a, 0xff, 0x44, 0x8d, 0x00}},  // inc qword ptr [rbp + r9*4]
    {Form::StoreImm32, 0, 0, 0, 13, 15, 8, 305419896, -7, 12, {0x4b, 0xc7, 0x84, 0xfd, 0x78, 0x56, 0x34, 0x12, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r13 + r15*8 + 305419896], -7
    {Form::IncMem, 0, 0, 0, 13, 15, 8, 305419896, 0, 8, {0x4b, 0xff, 0x84, 0xfd, 0x78, 0x56, 0x34, 0x12}},  // inc qword ptr [r13 + r15*8 + 305419896]
    {Form::StoreImm32, 0, 0, 0, 4, 12, 2, 127, -7, 9, {0x4a, 0xc7, 0x44, 0x64, 0x7f, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [rsp + r12*2 + 127], -7
    {Form::IncMem, 0, 0, 0, 4, 12, 2, 127, 0, 5, {0x4a, 0xff, 0x44, 0x64, 0x7f}},  // inc qword ptr [rsp + r12*2 + 127]
    {Form::StoreImm32, 0, 0, 0, 12, 5, 1, 128, -7, 12, {0x49, 0xc7, 0x84, 0x2c, 0x80, 0x00, 0x00, 0x00, 0xf9, 0xff, 0xff, 0xff}},  // mov qword ptr [r12 + rbp*1 + 128], -7
    {Form::IncMem, 0, 0, 0, 12, 5, 1, 128, 0, 8, {0x49, 0xff, 0x84, 0x2c, 0x80, 0x00, 0x00, 0x00}},  // inc qword ptr [r12 + rbp*1 + 128]
    {Form::StoreByteImm, 0, 0, 0, 0, 255, 1, 0, 171, 3, {0xc6, 0x00, 0xab}},  // mov byte ptr [rax], 0xab
    {Form::CmpByteImm, 0, 0, 0, 0, 255, 1, 0, 4, 3, {0x80, 0x38, 0x04}},  // cmp byte ptr [rax], 4
    {Form::TestByteMemImm, 0, 0, 0, 0, 255, 1, 0, 1, 3, {0xf6, 0x00, 0x01}},  // test byte ptr [rax], 1
    {Form::AluMemImm, 0, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x00, 0x03}},  // add qword ptr [rax], 3
    {Form::AluMemImm, 0, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x00, 0x00, 0x10, 0x00, 0x00}},  // add qword ptr [rax], 0x1000
    {Form::AluMemImm, 1, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x08, 0x03}},  // or qword ptr [rax], 3
    {Form::AluMemImm, 1, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x08, 0x00, 0x10, 0x00, 0x00}},  // or qword ptr [rax], 0x1000
    {Form::AluMemImm, 2, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x10, 0x03}},  // adc qword ptr [rax], 3
    {Form::AluMemImm, 2, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x10, 0x00, 0x10, 0x00, 0x00}},  // adc qword ptr [rax], 0x1000
    {Form::AluMemImm, 3, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x18, 0x03}},  // sbb qword ptr [rax], 3
    {Form::AluMemImm, 3, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x18, 0x00, 0x10, 0x00, 0x00}},  // sbb qword ptr [rax], 0x1000
    {Form::AluMemImm, 4, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x20, 0x03}},  // and qword ptr [rax], 3
    {Form::AluMemImm, 4, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x20, 0x00, 0x10, 0x00, 0x00}},  // and qword ptr [rax], 0x1000
    {Form::AluMemImm, 5, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x28, 0x03}},  // sub qword ptr [rax], 3
    {Form::AluMemImm, 5, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x28, 0x00, 0x10, 0x00, 0x00}},  // sub qword ptr [rax], 0x1000
    {Form::AluMemImm, 6, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x30, 0x03}},  // xor qword ptr [rax], 3
    {Form::AluMemImm, 6, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x30, 0x00, 0x10, 0x00, 0x00}},  // xor qword ptr [rax], 0x1000
    {Form::AluMemImm, 7, 0, 0, 0, 255, 1, 0, 3, 4, {0x48, 0x83, 0x38, 0x03}},  // cmp qword ptr [rax], 3
    {Form::AluMemImm, 7, 0, 0, 0, 255, 1, 0, 4096, 7, {0x48, 0x81, 0x38, 0x00, 0x10, 0x00, 0x00}},  // cmp qword ptr [rax], 0x1000
    {Form::StoreByteImm, 0, 0, 0, 4, 255, 1, 8, 171, 5, {0xc6, 0x44, 0x24, 0x08, 0xab}},  // mov byte ptr [rsp + 8], 0xab
    {Form::CmpByteImm, 0, 0, 0, 4, 255, 1, 8, 4, 5, {0x80, 0x7c, 0x24, 0x08, 0x04}},  // cmp byte ptr [rsp + 8], 4
    {Form::TestByteMemImm, 0, 0, 0, 4, 255, 1, 8, 1, 5, {0xf6, 0x44, 0x24, 0x08, 0x01}},  // test byte ptr [rsp + 8], 1
    {Form::AluMemImm, 0, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x44, 0x24, 0x08, 0x03}},  // add qword ptr [rsp + 8], 3
    {Form::AluMemImm, 0, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x44, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // add qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 1, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x4c, 0x24, 0x08, 0x03}},  // or qword ptr [rsp + 8], 3
    {Form::AluMemImm, 1, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x4c, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // or qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 2, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x54, 0x24, 0x08, 0x03}},  // adc qword ptr [rsp + 8], 3
    {Form::AluMemImm, 2, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x54, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // adc qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 3, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x5c, 0x24, 0x08, 0x03}},  // sbb qword ptr [rsp + 8], 3
    {Form::AluMemImm, 3, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x5c, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // sbb qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 4, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x64, 0x24, 0x08, 0x03}},  // and qword ptr [rsp + 8], 3
    {Form::AluMemImm, 4, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x64, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // and qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 5, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x6c, 0x24, 0x08, 0x03}},  // sub qword ptr [rsp + 8], 3
    {Form::AluMemImm, 5, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x6c, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // sub qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 6, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x74, 0x24, 0x08, 0x03}},  // xor qword ptr [rsp + 8], 3
    {Form::AluMemImm, 6, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x74, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // xor qword ptr [rsp + 8], 0x1000
    {Form::AluMemImm, 7, 0, 0, 4, 255, 1, 8, 3, 6, {0x48, 0x83, 0x7c, 0x24, 0x08, 0x03}},  // cmp qword ptr [rsp + 8], 3
    {Form::AluMemImm, 7, 0, 0, 4, 255, 1, 8, 4096, 9, {0x48, 0x81, 0x7c, 0x24, 0x08, 0x00, 0x10, 0x00, 0x00}},  // cmp qword ptr [rsp + 8], 0x1000
    {Form::StoreByteImm, 0, 0, 0, 13, 255, 1, 0, 171, 5, {0x41, 0xc6, 0x45, 0x00, 0xab}},  // mov byte ptr [r13], 0xab
    {Form::CmpByteImm, 0, 0, 0, 13, 255, 1, 0, 4, 5, {0x41, 0x80, 0x7d, 0x00, 0x04}},  // cmp byte ptr [r13], 4
    {Form::TestByteMemImm, 0, 0, 0, 13, 255, 1, 0, 1, 5, {0x41, 0xf6, 0x45, 0x00, 0x01}},  // test byte ptr [r13], 1
    {Form::AluMemImm, 0, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x45, 0x00, 0x03}},  // add qword ptr [r13], 3
    {Form::AluMemImm, 0, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x45, 0x00, 0x00, 0x10, 0x00, 0x00}},  // add qword ptr [r13], 0x1000
    {Form::AluMemImm, 1, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x4d, 0x00, 0x03}},  // or qword ptr [r13], 3
    {Form::AluMemImm, 1, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x4d, 0x00, 0x00, 0x10, 0x00, 0x00}},  // or qword ptr [r13], 0x1000
    {Form::AluMemImm, 2, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x55, 0x00, 0x03}},  // adc qword ptr [r13], 3
    {Form::AluMemImm, 2, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x55, 0x00, 0x00, 0x10, 0x00, 0x00}},  // adc qword ptr [r13], 0x1000
    {Form::AluMemImm, 3, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x5d, 0x00, 0x03}},  // sbb qword ptr [r13], 3
    {Form::AluMemImm, 3, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x5d, 0x00, 0x00, 0x10, 0x00, 0x00}},  // sbb qword ptr [r13], 0x1000
    {Form::AluMemImm, 4, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x65, 0x00, 0x03}},  // and qword ptr [r13], 3
    {Form::AluMemImm, 4, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x65, 0x00, 0x00, 0x10, 0x00, 0x00}},  // and qword ptr [r13], 0x1000
    {Form::AluMemImm, 5, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x6d, 0x00, 0x03}},  // sub qword ptr [r13], 3
    {Form::AluMemImm, 5, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x6d, 0x00, 0x00, 0x10, 0x00, 0x00}},  // sub qword ptr [r13], 0x1000
    {Form::AluMemImm, 6, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x75, 0x00, 0x03}},  // xor qword ptr [r13], 3
    {Form::AluMemImm, 6, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x75, 0x00, 0x00, 0x10, 0x00, 0x00}},  // xor qword ptr [r13], 0x1000
    {Form::AluMemImm, 7, 0, 0, 13, 255, 1, 0, 3, 5, {0x49, 0x83, 0x7d, 0x00, 0x03}},  // cmp qword ptr [r13], 3
    {Form::AluMemImm, 7, 0, 0, 13, 255, 1, 0, 4096, 8, {0x49, 0x81, 0x7d, 0x00, 0x00, 0x10, 0x00, 0x00}},  // cmp qword ptr [r13], 0x1000
    {Form::StoreByteImm, 0, 0, 0, 12, 9, 8, -4096, 171, 9, {0x43, 0xc6, 0x84, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0xab}},  // mov byte ptr [r12 + r9*8 - 4096], 0xab
    {Form::CmpByteImm, 0, 0, 0, 12, 9, 8, -4096, 4, 9, {0x43, 0x80, 0xbc, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x04}},  // cmp byte ptr [r12 + r9*8 - 4096], 4
    {Form::TestByteMemImm, 0, 0, 0, 12, 9, 8, -4096, 1, 9, {0x43, 0xf6, 0x84, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x01}},  // test byte ptr [r12 + r9*8 - 4096], 1
    {Form::AluMemImm, 0, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0x84, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // add qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 0, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0x84, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // add qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 1, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // or qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 1, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // or qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 2, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // adc qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 2, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // adc qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 3, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0x9c, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // sbb qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 3, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0x9c, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // sbb qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 4, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0xa4, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // and qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 4, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0xa4, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // and qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 5, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0xac, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // sub qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 5, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0xac, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // sub qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 6, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0xb4, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // xor qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 6, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0xb4, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // xor qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::AluMemImm, 7, 0, 0, 12, 9, 8, -4096, 3, 9, {0x4b, 0x83, 0xbc, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x03}},  // cmp qword ptr [r12 + r9*8 - 4096], 3
    {Form::AluMemImm, 7, 0, 0, 12, 9, 8, -4096, 4096, 12, {0x4b, 0x81, 0xbc, 0xcc, 0x00, 0xf0, 0xff, 0xff, 0x00, 0x10, 0x00, 0x00}},  // cmp qword ptr [r12 + r9*8 - 4096], 0x1000
    {Form::StoreByteImm, 0, 0, 0, 5, 255, 1, 74565, 171, 7, {0xc6, 0x85, 0x45, 0x23, 0x01, 0x00, 0xab}},  // mov byte ptr [rbp + 74565], 0xab
    {Form::CmpByteImm, 0, 0, 0, 5, 255, 1, 74565, 4, 7, {0x80, 0xbd, 0x45, 0x23, 0x01, 0x00, 0x04}},  // cmp byte ptr [rbp + 74565], 4
    {Form::TestByteMemImm, 0, 0, 0, 5, 255, 1, 74565, 1, 7, {0xf6, 0x85, 0x45, 0x23, 0x01, 0x00, 0x01}},  // test byte ptr [rbp + 74565], 1
    {Form::AluMemImm, 0, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0x85, 0x45, 0x23, 0x01, 0x00, 0x03}},  // add qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 0, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0x85, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // add qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 1, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0x8d, 0x45, 0x23, 0x01, 0x00, 0x03}},  // or qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 1, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0x8d, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // or qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 2, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0x95, 0x45, 0x23, 0x01, 0x00, 0x03}},  // adc qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 2, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0x95, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // adc qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 3, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0x9d, 0x45, 0x23, 0x01, 0x00, 0x03}},  // sbb qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 3, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0x9d, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // sbb qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 4, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0xa5, 0x45, 0x23, 0x01, 0x00, 0x03}},  // and qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 4, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0xa5, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // and qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 5, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0xad, 0x45, 0x23, 0x01, 0x00, 0x03}},  // sub qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 5, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0xad, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // sub qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 6, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0xb5, 0x45, 0x23, 0x01, 0x00, 0x03}},  // xor qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 6, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0xb5, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // xor qword ptr [rbp + 74565], 0x1000
    {Form::AluMemImm, 7, 0, 0, 5, 255, 1, 74565, 3, 8, {0x48, 0x83, 0xbd, 0x45, 0x23, 0x01, 0x00, 0x03}},  // cmp qword ptr [rbp + 74565], 3
    {Form::AluMemImm, 7, 0, 0, 5, 255, 1, 74565, 4096, 11, {0x48, 0x81, 0xbd, 0x45, 0x23, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00}},  // cmp qword ptr [rbp + 74565], 0x1000
    {Form::Movsd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xc2}},  // movsd xmm0, xmm2
    {Form::Movapd, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xc2}},  // movaps xmm0, xmm2
    {Form::Ucomisd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xc2}},  // ucomisd xmm0, xmm2
    {Form::Cvtsd2ss, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xc2}},  // cvtsd2ss xmm0, xmm2
    {Form::Cvtss2sd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xc2}},  // cvtss2sd xmm0, xmm2
    {Form::Xorpd, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xc2}},  // xorps xmm0, xmm2
    {Form::Andpd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xc2}},  // andpd xmm0, xmm2
    {Form::Unpcklpd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xc2}},  // unpcklpd xmm0, xmm2
    {Form::Unpckhpd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xc2}},  // unpckhpd xmm0, xmm2
    {Form::Punpcklqdq, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xc2}},  // punpcklqdq xmm0, xmm2
    {Form::Movhlps, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xc2}},  // movhlps xmm0, xmm2
    {Form::Movlhps, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xc2}},  // movlhps xmm0, xmm2
    {Form::Shufpd, 0, 0, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xc2, 0x01}},  // shufpd xmm0, xmm2, 1
    {Form::Pxor, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xc2}},  // xorps xmm0, xmm2
    {Form::Cmpsd, 1, 0, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xc2, 0x01}},  // cmpltsd xmm0, xmm2
    {Form::Roundsd, 0, 0, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xc2, 0x09}},  // roundsd xmm0, xmm2, 9
    {Form::Sd, 88, 0, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xc2}},  // addsd xmm0, xmm2
    {Form::Pd, 89, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xc2}},  // mulpd xmm0, xmm2
    {Form::Ps, 89, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xc2}},  // mulps xmm0, xmm2
    {Form::Cvtps2pd, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xc2}},  // cvtps2pd xmm0, xmm2
    {Form::Unpcklps, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xc2}},  // unpcklps xmm0, xmm2
    {Form::Unpckhps, 0, 0, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xc2}},  // unpckhps xmm0, xmm2
    {Form::Packssdw, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xc2}},  // packssdw xmm0, xmm2
    {Form::Packsswb, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xc2}},  // packsswb xmm0, xmm2
    {Form::Punpcklbw, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xc2}},  // punpcklbw xmm0, xmm2
    {Form::Punpcklwd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xc2}},  // punpcklwd xmm0, xmm2
    {Form::Punpckldq, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xc2}},  // punpckldq xmm0, xmm2
    {Form::Pcmpgtd, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xc2}},  // pcmpgtd xmm0, xmm2
    {Form::Pand, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xc2}},  // pand xmm0, xmm2
    {Form::Pandn, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xc2}},  // pandn xmm0, xmm2
    {Form::Por, 0, 0, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xc2}},  // por xmm0, xmm2
    {Form::Cmpps, 0, 0, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xc2, 0x01}},  // cmpps xmm0, xmm2, 1
    {Form::Cmppd, 0, 0, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xc2, 0x01}},  // cmppd xmm0, xmm2, 1
    {Form::Shufps, 0, 0, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xc2, 0x01}},  // shufps xmm0, xmm2, 1
    {Form::Pshufd, 0, 0, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xc2, 0x01}},  // pshufd xmm0, xmm2, 1
    {Form::Movmskps, 0, 2, 0, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd0}},  // movmskps edx, xmm0
    {Form::Movmskpd, 0, 2, 0, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd0}},  // movmskpd edx, xmm0
    {Form::MovqToXmm, 0, 0, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xc2}},  // movq xmm0, rdx
    {Form::MovqFromXmm, 0, 2, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xc2}},  // movq rdx, xmm0
    {Form::Cvtsi2sd, 0, 0, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xc2}},  // cvtsi2sd xmm0, rdx
    {Form::Cvttsd2si, 0, 2, 0, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd0}},  // cvttsd2si rdx, xmm0
    {Form::Movsd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xca}},  // movsd xmm1, xmm2
    {Form::Movapd, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xca}},  // movaps xmm1, xmm2
    {Form::Ucomisd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xca}},  // ucomisd xmm1, xmm2
    {Form::Cvtsd2ss, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xca}},  // cvtsd2ss xmm1, xmm2
    {Form::Cvtss2sd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xca}},  // cvtss2sd xmm1, xmm2
    {Form::Xorpd, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xca}},  // xorps xmm1, xmm2
    {Form::Andpd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xca}},  // andpd xmm1, xmm2
    {Form::Unpcklpd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xca}},  // unpcklpd xmm1, xmm2
    {Form::Unpckhpd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xca}},  // unpckhpd xmm1, xmm2
    {Form::Punpcklqdq, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xca}},  // punpcklqdq xmm1, xmm2
    {Form::Movhlps, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xca}},  // movhlps xmm1, xmm2
    {Form::Movlhps, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xca}},  // movlhps xmm1, xmm2
    {Form::Shufpd, 0, 1, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xca, 0x01}},  // shufpd xmm1, xmm2, 1
    {Form::Pxor, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xca}},  // xorps xmm1, xmm2
    {Form::Cmpsd, 1, 1, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xca, 0x01}},  // cmpltsd xmm1, xmm2
    {Form::Roundsd, 0, 1, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xca, 0x09}},  // roundsd xmm1, xmm2, 9
    {Form::Sd, 88, 1, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xca}},  // addsd xmm1, xmm2
    {Form::Pd, 89, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xca}},  // mulpd xmm1, xmm2
    {Form::Ps, 89, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xca}},  // mulps xmm1, xmm2
    {Form::Cvtps2pd, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xca}},  // cvtps2pd xmm1, xmm2
    {Form::Unpcklps, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xca}},  // unpcklps xmm1, xmm2
    {Form::Unpckhps, 0, 1, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xca}},  // unpckhps xmm1, xmm2
    {Form::Packssdw, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xca}},  // packssdw xmm1, xmm2
    {Form::Packsswb, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xca}},  // packsswb xmm1, xmm2
    {Form::Punpcklbw, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xca}},  // punpcklbw xmm1, xmm2
    {Form::Punpcklwd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xca}},  // punpcklwd xmm1, xmm2
    {Form::Punpckldq, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xca}},  // punpckldq xmm1, xmm2
    {Form::Pcmpgtd, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xca}},  // pcmpgtd xmm1, xmm2
    {Form::Pand, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xca}},  // pand xmm1, xmm2
    {Form::Pandn, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xca}},  // pandn xmm1, xmm2
    {Form::Por, 0, 1, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xca}},  // por xmm1, xmm2
    {Form::Cmpps, 0, 1, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xca, 0x01}},  // cmpps xmm1, xmm2, 1
    {Form::Cmppd, 0, 1, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xca, 0x01}},  // cmppd xmm1, xmm2, 1
    {Form::Shufps, 0, 1, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xca, 0x01}},  // shufps xmm1, xmm2, 1
    {Form::Pshufd, 0, 1, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xca, 0x01}},  // pshufd xmm1, xmm2, 1
    {Form::Movmskps, 0, 2, 1, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd1}},  // movmskps edx, xmm1
    {Form::Movmskpd, 0, 2, 1, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd1}},  // movmskpd edx, xmm1
    {Form::MovqToXmm, 0, 1, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xca}},  // movq xmm1, rdx
    {Form::MovqFromXmm, 0, 2, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xca}},  // movq rdx, xmm1
    {Form::Cvtsi2sd, 0, 1, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xca}},  // cvtsi2sd xmm1, rdx
    {Form::Cvttsd2si, 0, 2, 1, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd1}},  // cvttsd2si rdx, xmm1
    {Form::Movsd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xd2}},  // movsd xmm2, xmm2
    {Form::Movapd, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xd2}},  // movaps xmm2, xmm2
    {Form::Ucomisd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xd2}},  // ucomisd xmm2, xmm2
    {Form::Cvtsd2ss, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xd2}},  // cvtsd2ss xmm2, xmm2
    {Form::Cvtss2sd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xd2}},  // cvtss2sd xmm2, xmm2
    {Form::Xorpd, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xd2}},  // xorps xmm2, xmm2
    {Form::Andpd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xd2}},  // andpd xmm2, xmm2
    {Form::Unpcklpd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xd2}},  // unpcklpd xmm2, xmm2
    {Form::Unpckhpd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xd2}},  // unpckhpd xmm2, xmm2
    {Form::Punpcklqdq, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xd2}},  // punpcklqdq xmm2, xmm2
    {Form::Movhlps, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xd2}},  // movhlps xmm2, xmm2
    {Form::Movlhps, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xd2}},  // movlhps xmm2, xmm2
    {Form::Shufpd, 0, 2, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xd2, 0x01}},  // shufpd xmm2, xmm2, 1
    {Form::Pxor, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xd2}},  // xorps xmm2, xmm2
    {Form::Cmpsd, 1, 2, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xd2, 0x01}},  // cmpltsd xmm2, xmm2
    {Form::Roundsd, 0, 2, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xd2, 0x09}},  // roundsd xmm2, xmm2, 9
    {Form::Sd, 88, 2, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xd2}},  // addsd xmm2, xmm2
    {Form::Pd, 89, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xd2}},  // mulpd xmm2, xmm2
    {Form::Ps, 89, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xd2}},  // mulps xmm2, xmm2
    {Form::Cvtps2pd, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xd2}},  // cvtps2pd xmm2, xmm2
    {Form::Unpcklps, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xd2}},  // unpcklps xmm2, xmm2
    {Form::Unpckhps, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xd2}},  // unpckhps xmm2, xmm2
    {Form::Packssdw, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xd2}},  // packssdw xmm2, xmm2
    {Form::Packsswb, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xd2}},  // packsswb xmm2, xmm2
    {Form::Punpcklbw, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xd2}},  // punpcklbw xmm2, xmm2
    {Form::Punpcklwd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xd2}},  // punpcklwd xmm2, xmm2
    {Form::Punpckldq, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xd2}},  // punpckldq xmm2, xmm2
    {Form::Pcmpgtd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xd2}},  // pcmpgtd xmm2, xmm2
    {Form::Pand, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xd2}},  // pand xmm2, xmm2
    {Form::Pandn, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xd2}},  // pandn xmm2, xmm2
    {Form::Por, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xd2}},  // por xmm2, xmm2
    {Form::Cmpps, 0, 2, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xd2, 0x01}},  // cmpps xmm2, xmm2, 1
    {Form::Cmppd, 0, 2, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xd2, 0x01}},  // cmppd xmm2, xmm2, 1
    {Form::Shufps, 0, 2, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xd2, 0x01}},  // shufps xmm2, xmm2, 1
    {Form::Pshufd, 0, 2, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xd2, 0x01}},  // pshufd xmm2, xmm2, 1
    {Form::Movmskps, 0, 2, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd2}},  // movmskps edx, xmm2
    {Form::Movmskpd, 0, 2, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd2}},  // movmskpd edx, xmm2
    {Form::MovqToXmm, 0, 2, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xd2}},  // movq xmm2, rdx
    {Form::MovqFromXmm, 0, 2, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xd2}},  // movq rdx, xmm2
    {Form::Cvtsi2sd, 0, 2, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xd2}},  // cvtsi2sd xmm2, rdx
    {Form::Cvttsd2si, 0, 2, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd2}},  // cvttsd2si rdx, xmm2
    {Form::Movsd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xda}},  // movsd xmm3, xmm2
    {Form::Movapd, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xda}},  // movaps xmm3, xmm2
    {Form::Ucomisd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xda}},  // ucomisd xmm3, xmm2
    {Form::Cvtsd2ss, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xda}},  // cvtsd2ss xmm3, xmm2
    {Form::Cvtss2sd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xda}},  // cvtss2sd xmm3, xmm2
    {Form::Xorpd, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xda}},  // xorps xmm3, xmm2
    {Form::Andpd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xda}},  // andpd xmm3, xmm2
    {Form::Unpcklpd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xda}},  // unpcklpd xmm3, xmm2
    {Form::Unpckhpd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xda}},  // unpckhpd xmm3, xmm2
    {Form::Punpcklqdq, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xda}},  // punpcklqdq xmm3, xmm2
    {Form::Movhlps, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xda}},  // movhlps xmm3, xmm2
    {Form::Movlhps, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xda}},  // movlhps xmm3, xmm2
    {Form::Shufpd, 0, 3, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xda, 0x01}},  // shufpd xmm3, xmm2, 1
    {Form::Pxor, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xda}},  // xorps xmm3, xmm2
    {Form::Cmpsd, 1, 3, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xda, 0x01}},  // cmpltsd xmm3, xmm2
    {Form::Roundsd, 0, 3, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xda, 0x09}},  // roundsd xmm3, xmm2, 9
    {Form::Sd, 88, 3, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xda}},  // addsd xmm3, xmm2
    {Form::Pd, 89, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xda}},  // mulpd xmm3, xmm2
    {Form::Ps, 89, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xda}},  // mulps xmm3, xmm2
    {Form::Cvtps2pd, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xda}},  // cvtps2pd xmm3, xmm2
    {Form::Unpcklps, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xda}},  // unpcklps xmm3, xmm2
    {Form::Unpckhps, 0, 3, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xda}},  // unpckhps xmm3, xmm2
    {Form::Packssdw, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xda}},  // packssdw xmm3, xmm2
    {Form::Packsswb, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xda}},  // packsswb xmm3, xmm2
    {Form::Punpcklbw, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xda}},  // punpcklbw xmm3, xmm2
    {Form::Punpcklwd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xda}},  // punpcklwd xmm3, xmm2
    {Form::Punpckldq, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xda}},  // punpckldq xmm3, xmm2
    {Form::Pcmpgtd, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xda}},  // pcmpgtd xmm3, xmm2
    {Form::Pand, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xda}},  // pand xmm3, xmm2
    {Form::Pandn, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xda}},  // pandn xmm3, xmm2
    {Form::Por, 0, 3, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xda}},  // por xmm3, xmm2
    {Form::Cmpps, 0, 3, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xda, 0x01}},  // cmpps xmm3, xmm2, 1
    {Form::Cmppd, 0, 3, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xda, 0x01}},  // cmppd xmm3, xmm2, 1
    {Form::Shufps, 0, 3, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xda, 0x01}},  // shufps xmm3, xmm2, 1
    {Form::Pshufd, 0, 3, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xda, 0x01}},  // pshufd xmm3, xmm2, 1
    {Form::Movmskps, 0, 2, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd3}},  // movmskps edx, xmm3
    {Form::Movmskpd, 0, 2, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd3}},  // movmskpd edx, xmm3
    {Form::MovqToXmm, 0, 3, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xda}},  // movq xmm3, rdx
    {Form::MovqFromXmm, 0, 2, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xda}},  // movq rdx, xmm3
    {Form::Cvtsi2sd, 0, 3, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xda}},  // cvtsi2sd xmm3, rdx
    {Form::Cvttsd2si, 0, 2, 3, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd3}},  // cvttsd2si rdx, xmm3
    {Form::Movsd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xe2}},  // movsd xmm4, xmm2
    {Form::Movapd, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xe2}},  // movaps xmm4, xmm2
    {Form::Ucomisd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xe2}},  // ucomisd xmm4, xmm2
    {Form::Cvtsd2ss, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xe2}},  // cvtsd2ss xmm4, xmm2
    {Form::Cvtss2sd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xe2}},  // cvtss2sd xmm4, xmm2
    {Form::Xorpd, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xe2}},  // xorps xmm4, xmm2
    {Form::Andpd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xe2}},  // andpd xmm4, xmm2
    {Form::Unpcklpd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xe2}},  // unpcklpd xmm4, xmm2
    {Form::Unpckhpd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xe2}},  // unpckhpd xmm4, xmm2
    {Form::Punpcklqdq, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xe2}},  // punpcklqdq xmm4, xmm2
    {Form::Movhlps, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xe2}},  // movhlps xmm4, xmm2
    {Form::Movlhps, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xe2}},  // movlhps xmm4, xmm2
    {Form::Shufpd, 0, 4, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xe2, 0x01}},  // shufpd xmm4, xmm2, 1
    {Form::Pxor, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xe2}},  // xorps xmm4, xmm2
    {Form::Cmpsd, 1, 4, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xe2, 0x01}},  // cmpltsd xmm4, xmm2
    {Form::Roundsd, 0, 4, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xe2, 0x09}},  // roundsd xmm4, xmm2, 9
    {Form::Sd, 88, 4, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xe2}},  // addsd xmm4, xmm2
    {Form::Pd, 89, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xe2}},  // mulpd xmm4, xmm2
    {Form::Ps, 89, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xe2}},  // mulps xmm4, xmm2
    {Form::Cvtps2pd, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xe2}},  // cvtps2pd xmm4, xmm2
    {Form::Unpcklps, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xe2}},  // unpcklps xmm4, xmm2
    {Form::Unpckhps, 0, 4, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xe2}},  // unpckhps xmm4, xmm2
    {Form::Packssdw, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xe2}},  // packssdw xmm4, xmm2
    {Form::Packsswb, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xe2}},  // packsswb xmm4, xmm2
    {Form::Punpcklbw, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xe2}},  // punpcklbw xmm4, xmm2
    {Form::Punpcklwd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xe2}},  // punpcklwd xmm4, xmm2
    {Form::Punpckldq, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xe2}},  // punpckldq xmm4, xmm2
    {Form::Pcmpgtd, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xe2}},  // pcmpgtd xmm4, xmm2
    {Form::Pand, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xe2}},  // pand xmm4, xmm2
    {Form::Pandn, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xe2}},  // pandn xmm4, xmm2
    {Form::Por, 0, 4, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xe2}},  // por xmm4, xmm2
    {Form::Cmpps, 0, 4, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xe2, 0x01}},  // cmpps xmm4, xmm2, 1
    {Form::Cmppd, 0, 4, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xe2, 0x01}},  // cmppd xmm4, xmm2, 1
    {Form::Shufps, 0, 4, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xe2, 0x01}},  // shufps xmm4, xmm2, 1
    {Form::Pshufd, 0, 4, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xe2, 0x01}},  // pshufd xmm4, xmm2, 1
    {Form::Movmskps, 0, 2, 4, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd4}},  // movmskps edx, xmm4
    {Form::Movmskpd, 0, 2, 4, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd4}},  // movmskpd edx, xmm4
    {Form::MovqToXmm, 0, 4, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xe2}},  // movq xmm4, rdx
    {Form::MovqFromXmm, 0, 2, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xe2}},  // movq rdx, xmm4
    {Form::Cvtsi2sd, 0, 4, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xe2}},  // cvtsi2sd xmm4, rdx
    {Form::Cvttsd2si, 0, 2, 4, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd4}},  // cvttsd2si rdx, xmm4
    {Form::Movsd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xea}},  // movsd xmm5, xmm2
    {Form::Movapd, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xea}},  // movaps xmm5, xmm2
    {Form::Ucomisd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xea}},  // ucomisd xmm5, xmm2
    {Form::Cvtsd2ss, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xea}},  // cvtsd2ss xmm5, xmm2
    {Form::Cvtss2sd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xea}},  // cvtss2sd xmm5, xmm2
    {Form::Xorpd, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xea}},  // xorps xmm5, xmm2
    {Form::Andpd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xea}},  // andpd xmm5, xmm2
    {Form::Unpcklpd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xea}},  // unpcklpd xmm5, xmm2
    {Form::Unpckhpd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xea}},  // unpckhpd xmm5, xmm2
    {Form::Punpcklqdq, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xea}},  // punpcklqdq xmm5, xmm2
    {Form::Movhlps, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xea}},  // movhlps xmm5, xmm2
    {Form::Movlhps, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xea}},  // movlhps xmm5, xmm2
    {Form::Shufpd, 0, 5, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xea, 0x01}},  // shufpd xmm5, xmm2, 1
    {Form::Pxor, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xea}},  // xorps xmm5, xmm2
    {Form::Cmpsd, 1, 5, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xea, 0x01}},  // cmpltsd xmm5, xmm2
    {Form::Roundsd, 0, 5, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xea, 0x09}},  // roundsd xmm5, xmm2, 9
    {Form::Sd, 88, 5, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xea}},  // addsd xmm5, xmm2
    {Form::Pd, 89, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xea}},  // mulpd xmm5, xmm2
    {Form::Ps, 89, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xea}},  // mulps xmm5, xmm2
    {Form::Cvtps2pd, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xea}},  // cvtps2pd xmm5, xmm2
    {Form::Unpcklps, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xea}},  // unpcklps xmm5, xmm2
    {Form::Unpckhps, 0, 5, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xea}},  // unpckhps xmm5, xmm2
    {Form::Packssdw, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xea}},  // packssdw xmm5, xmm2
    {Form::Packsswb, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xea}},  // packsswb xmm5, xmm2
    {Form::Punpcklbw, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xea}},  // punpcklbw xmm5, xmm2
    {Form::Punpcklwd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xea}},  // punpcklwd xmm5, xmm2
    {Form::Punpckldq, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xea}},  // punpckldq xmm5, xmm2
    {Form::Pcmpgtd, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xea}},  // pcmpgtd xmm5, xmm2
    {Form::Pand, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xea}},  // pand xmm5, xmm2
    {Form::Pandn, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xea}},  // pandn xmm5, xmm2
    {Form::Por, 0, 5, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xea}},  // por xmm5, xmm2
    {Form::Cmpps, 0, 5, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xea, 0x01}},  // cmpps xmm5, xmm2, 1
    {Form::Cmppd, 0, 5, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xea, 0x01}},  // cmppd xmm5, xmm2, 1
    {Form::Shufps, 0, 5, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xea, 0x01}},  // shufps xmm5, xmm2, 1
    {Form::Pshufd, 0, 5, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xea, 0x01}},  // pshufd xmm5, xmm2, 1
    {Form::Movmskps, 0, 2, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd5}},  // movmskps edx, xmm5
    {Form::Movmskpd, 0, 2, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd5}},  // movmskpd edx, xmm5
    {Form::MovqToXmm, 0, 5, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xea}},  // movq xmm5, rdx
    {Form::MovqFromXmm, 0, 2, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xea}},  // movq rdx, xmm5
    {Form::Cvtsi2sd, 0, 5, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xea}},  // cvtsi2sd xmm5, rdx
    {Form::Cvttsd2si, 0, 2, 5, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd5}},  // cvttsd2si rdx, xmm5
    {Form::Movsd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xf2}},  // movsd xmm6, xmm2
    {Form::Movapd, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xf2}},  // movaps xmm6, xmm2
    {Form::Ucomisd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xf2}},  // ucomisd xmm6, xmm2
    {Form::Cvtsd2ss, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xf2}},  // cvtsd2ss xmm6, xmm2
    {Form::Cvtss2sd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xf2}},  // cvtss2sd xmm6, xmm2
    {Form::Xorpd, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xf2}},  // xorps xmm6, xmm2
    {Form::Andpd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xf2}},  // andpd xmm6, xmm2
    {Form::Unpcklpd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xf2}},  // unpcklpd xmm6, xmm2
    {Form::Unpckhpd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xf2}},  // unpckhpd xmm6, xmm2
    {Form::Punpcklqdq, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xf2}},  // punpcklqdq xmm6, xmm2
    {Form::Movhlps, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xf2}},  // movhlps xmm6, xmm2
    {Form::Movlhps, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xf2}},  // movlhps xmm6, xmm2
    {Form::Shufpd, 0, 6, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xf2, 0x01}},  // shufpd xmm6, xmm2, 1
    {Form::Pxor, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xf2}},  // xorps xmm6, xmm2
    {Form::Cmpsd, 1, 6, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xf2, 0x01}},  // cmpltsd xmm6, xmm2
    {Form::Roundsd, 0, 6, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xf2, 0x09}},  // roundsd xmm6, xmm2, 9
    {Form::Sd, 88, 6, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xf2}},  // addsd xmm6, xmm2
    {Form::Pd, 89, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xf2}},  // mulpd xmm6, xmm2
    {Form::Ps, 89, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xf2}},  // mulps xmm6, xmm2
    {Form::Cvtps2pd, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xf2}},  // cvtps2pd xmm6, xmm2
    {Form::Unpcklps, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xf2}},  // unpcklps xmm6, xmm2
    {Form::Unpckhps, 0, 6, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xf2}},  // unpckhps xmm6, xmm2
    {Form::Packssdw, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xf2}},  // packssdw xmm6, xmm2
    {Form::Packsswb, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xf2}},  // packsswb xmm6, xmm2
    {Form::Punpcklbw, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xf2}},  // punpcklbw xmm6, xmm2
    {Form::Punpcklwd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xf2}},  // punpcklwd xmm6, xmm2
    {Form::Punpckldq, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xf2}},  // punpckldq xmm6, xmm2
    {Form::Pcmpgtd, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xf2}},  // pcmpgtd xmm6, xmm2
    {Form::Pand, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xf2}},  // pand xmm6, xmm2
    {Form::Pandn, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xf2}},  // pandn xmm6, xmm2
    {Form::Por, 0, 6, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xf2}},  // por xmm6, xmm2
    {Form::Cmpps, 0, 6, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xf2, 0x01}},  // cmpps xmm6, xmm2, 1
    {Form::Cmppd, 0, 6, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xf2, 0x01}},  // cmppd xmm6, xmm2, 1
    {Form::Shufps, 0, 6, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xf2, 0x01}},  // shufps xmm6, xmm2, 1
    {Form::Pshufd, 0, 6, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xf2, 0x01}},  // pshufd xmm6, xmm2, 1
    {Form::Movmskps, 0, 2, 6, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd6}},  // movmskps edx, xmm6
    {Form::Movmskpd, 0, 2, 6, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd6}},  // movmskpd edx, xmm6
    {Form::MovqToXmm, 0, 6, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xf2}},  // movq xmm6, rdx
    {Form::MovqFromXmm, 0, 2, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xf2}},  // movq rdx, xmm6
    {Form::Cvtsi2sd, 0, 6, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xf2}},  // cvtsi2sd xmm6, rdx
    {Form::Cvttsd2si, 0, 2, 6, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd6}},  // cvttsd2si rdx, xmm6
    {Form::Movsd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0xfa}},  // movsd xmm7, xmm2
    {Form::Movapd, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x28, 0xfa}},  // movaps xmm7, xmm2
    {Form::Ucomisd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0xfa}},  // ucomisd xmm7, xmm2
    {Form::Cvtsd2ss, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5a, 0xfa}},  // cvtsd2ss xmm7, xmm2
    {Form::Cvtss2sd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0xf3, 0x0f, 0x5a, 0xfa}},  // cvtss2sd xmm7, xmm2
    {Form::Xorpd, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xfa}},  // xorps xmm7, xmm2
    {Form::Andpd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0xfa}},  // andpd xmm7, xmm2
    {Form::Unpcklpd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x14, 0xfa}},  // unpcklpd xmm7, xmm2
    {Form::Unpckhpd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x15, 0xfa}},  // unpckhpd xmm7, xmm2
    {Form::Punpcklqdq, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6c, 0xfa}},  // punpcklqdq xmm7, xmm2
    {Form::Movhlps, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x12, 0xfa}},  // movhlps xmm7, xmm2
    {Form::Movlhps, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x16, 0xfa}},  // movlhps xmm7, xmm2
    {Form::Shufpd, 0, 7, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc6, 0xfa, 0x01}},  // shufpd xmm7, xmm2, 1
    {Form::Pxor, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x57, 0xfa}},  // xorps xmm7, xmm2
    {Form::Cmpsd, 1, 7, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0xc2, 0xfa, 0x01}},  // cmpltsd xmm7, xmm2
    {Form::Roundsd, 0, 7, 2, 255, 255, 1, 0, 9, 6, {0x66, 0x0f, 0x3a, 0x0b, 0xfa, 0x09}},  // roundsd xmm7, xmm2, 9
    {Form::Sd, 88, 7, 2, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xfa}},  // addsd xmm7, xmm2
    {Form::Pd, 89, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xfa}},  // mulpd xmm7, xmm2
    {Form::Ps, 89, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xfa}},  // mulps xmm7, xmm2
    {Form::Cvtps2pd, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x5a, 0xfa}},  // cvtps2pd xmm7, xmm2
    {Form::Unpcklps, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x14, 0xfa}},  // unpcklps xmm7, xmm2
    {Form::Unpckhps, 0, 7, 2, 255, 255, 1, 0, 0, 3, {0x0f, 0x15, 0xfa}},  // unpckhps xmm7, xmm2
    {Form::Packssdw, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x6b, 0xfa}},  // packssdw xmm7, xmm2
    {Form::Packsswb, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x63, 0xfa}},  // packsswb xmm7, xmm2
    {Form::Punpcklbw, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x60, 0xfa}},  // punpcklbw xmm7, xmm2
    {Form::Punpcklwd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x61, 0xfa}},  // punpcklwd xmm7, xmm2
    {Form::Punpckldq, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x62, 0xfa}},  // punpckldq xmm7, xmm2
    {Form::Pcmpgtd, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x66, 0xfa}},  // pcmpgtd xmm7, xmm2
    {Form::Pand, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdb, 0xfa}},  // pand xmm7, xmm2
    {Form::Pandn, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xdf, 0xfa}},  // pandn xmm7, xmm2
    {Form::Por, 0, 7, 2, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0xeb, 0xfa}},  // por xmm7, xmm2
    {Form::Cmpps, 0, 7, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc2, 0xfa, 0x01}},  // cmpps xmm7, xmm2, 1
    {Form::Cmppd, 0, 7, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0xc2, 0xfa, 0x01}},  // cmppd xmm7, xmm2, 1
    {Form::Shufps, 0, 7, 2, 255, 255, 1, 0, 1, 4, {0x0f, 0xc6, 0xfa, 0x01}},  // shufps xmm7, xmm2, 1
    {Form::Pshufd, 0, 7, 2, 255, 255, 1, 0, 1, 5, {0x66, 0x0f, 0x70, 0xfa, 0x01}},  // pshufd xmm7, xmm2, 1
    {Form::Movmskps, 0, 2, 7, 255, 255, 1, 0, 0, 3, {0x0f, 0x50, 0xd7}},  // movmskps edx, xmm7
    {Form::Movmskpd, 0, 2, 7, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x50, 0xd7}},  // movmskpd edx, xmm7
    {Form::MovqToXmm, 0, 7, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x6e, 0xfa}},  // movq xmm7, rdx
    {Form::MovqFromXmm, 0, 2, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x48, 0x0f, 0x7e, 0xfa}},  // movq rdx, xmm7
    {Form::Cvtsi2sd, 0, 7, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2a, 0xfa}},  // cvtsi2sd xmm7, rdx
    {Form::Cvttsd2si, 0, 2, 7, 255, 255, 1, 0, 0, 5, {0xf2, 0x48, 0x0f, 0x2c, 0xd7}},  // cvttsd2si rdx, xmm7
    {Form::Movsd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xc2}},  // movsd xmm8, xmm2
    {Form::Movapd, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xc2}},  // movaps xmm8, xmm2
    {Form::Ucomisd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xc2}},  // ucomisd xmm8, xmm2
    {Form::Cvtsd2ss, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xc2}},  // cvtsd2ss xmm8, xmm2
    {Form::Cvtss2sd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xc2}},  // cvtss2sd xmm8, xmm2
    {Form::Xorpd, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xc2}},  // xorps xmm8, xmm2
    {Form::Andpd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xc2}},  // andpd xmm8, xmm2
    {Form::Unpcklpd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xc2}},  // unpcklpd xmm8, xmm2
    {Form::Unpckhpd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xc2}},  // unpckhpd xmm8, xmm2
    {Form::Punpcklqdq, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xc2}},  // punpcklqdq xmm8, xmm2
    {Form::Movhlps, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xc2}},  // movhlps xmm8, xmm2
    {Form::Movlhps, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xc2}},  // movlhps xmm8, xmm2
    {Form::Shufpd, 0, 8, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xc2, 0x01}},  // shufpd xmm8, xmm2, 1
    {Form::Pxor, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xc2}},  // xorps xmm8, xmm2
    {Form::Cmpsd, 1, 8, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xc2, 0x01}},  // cmpltsd xmm8, xmm2
    {Form::Roundsd, 0, 8, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xc2, 0x09}},  // roundsd xmm8, xmm2, 9
    {Form::Sd, 88, 8, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xc2}},  // addsd xmm8, xmm2
    {Form::Pd, 89, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xc2}},  // mulpd xmm8, xmm2
    {Form::Ps, 89, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xc2}},  // mulps xmm8, xmm2
    {Form::Cvtps2pd, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xc2}},  // cvtps2pd xmm8, xmm2
    {Form::Unpcklps, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xc2}},  // unpcklps xmm8, xmm2
    {Form::Unpckhps, 0, 8, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xc2}},  // unpckhps xmm8, xmm2
    {Form::Packssdw, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xc2}},  // packssdw xmm8, xmm2
    {Form::Packsswb, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xc2}},  // packsswb xmm8, xmm2
    {Form::Punpcklbw, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xc2}},  // punpcklbw xmm8, xmm2
    {Form::Punpcklwd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xc2}},  // punpcklwd xmm8, xmm2
    {Form::Punpckldq, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xc2}},  // punpckldq xmm8, xmm2
    {Form::Pcmpgtd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xc2}},  // pcmpgtd xmm8, xmm2
    {Form::Pand, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xc2}},  // pand xmm8, xmm2
    {Form::Pandn, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xc2}},  // pandn xmm8, xmm2
    {Form::Por, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xc2}},  // por xmm8, xmm2
    {Form::Cmpps, 0, 8, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xc2, 0x01}},  // cmpps xmm8, xmm2, 1
    {Form::Cmppd, 0, 8, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xc2, 0x01}},  // cmppd xmm8, xmm2, 1
    {Form::Shufps, 0, 8, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xc2, 0x01}},  // shufps xmm8, xmm2, 1
    {Form::Pshufd, 0, 8, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xc2, 0x01}},  // pshufd xmm8, xmm2, 1
    {Form::Movmskps, 0, 2, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd0}},  // movmskps edx, xmm8
    {Form::Movmskpd, 0, 2, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd0}},  // movmskpd edx, xmm8
    {Form::MovqToXmm, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xc2}},  // movq xmm8, rdx
    {Form::MovqFromXmm, 0, 2, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xc2}},  // movq rdx, xmm8
    {Form::Cvtsi2sd, 0, 8, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xc2}},  // cvtsi2sd xmm8, rdx
    {Form::Cvttsd2si, 0, 2, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd0}},  // cvttsd2si rdx, xmm8
    {Form::Movsd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xca}},  // movsd xmm9, xmm2
    {Form::Movapd, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xca}},  // movaps xmm9, xmm2
    {Form::Ucomisd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xca}},  // ucomisd xmm9, xmm2
    {Form::Cvtsd2ss, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xca}},  // cvtsd2ss xmm9, xmm2
    {Form::Cvtss2sd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xca}},  // cvtss2sd xmm9, xmm2
    {Form::Xorpd, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xca}},  // xorps xmm9, xmm2
    {Form::Andpd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xca}},  // andpd xmm9, xmm2
    {Form::Unpcklpd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xca}},  // unpcklpd xmm9, xmm2
    {Form::Unpckhpd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xca}},  // unpckhpd xmm9, xmm2
    {Form::Punpcklqdq, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xca}},  // punpcklqdq xmm9, xmm2
    {Form::Movhlps, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xca}},  // movhlps xmm9, xmm2
    {Form::Movlhps, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xca}},  // movlhps xmm9, xmm2
    {Form::Shufpd, 0, 9, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xca, 0x01}},  // shufpd xmm9, xmm2, 1
    {Form::Pxor, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xca}},  // xorps xmm9, xmm2
    {Form::Cmpsd, 1, 9, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xca, 0x01}},  // cmpltsd xmm9, xmm2
    {Form::Roundsd, 0, 9, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xca, 0x09}},  // roundsd xmm9, xmm2, 9
    {Form::Sd, 88, 9, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xca}},  // addsd xmm9, xmm2
    {Form::Pd, 89, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xca}},  // mulpd xmm9, xmm2
    {Form::Ps, 89, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xca}},  // mulps xmm9, xmm2
    {Form::Cvtps2pd, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xca}},  // cvtps2pd xmm9, xmm2
    {Form::Unpcklps, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xca}},  // unpcklps xmm9, xmm2
    {Form::Unpckhps, 0, 9, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xca}},  // unpckhps xmm9, xmm2
    {Form::Packssdw, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xca}},  // packssdw xmm9, xmm2
    {Form::Packsswb, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xca}},  // packsswb xmm9, xmm2
    {Form::Punpcklbw, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xca}},  // punpcklbw xmm9, xmm2
    {Form::Punpcklwd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xca}},  // punpcklwd xmm9, xmm2
    {Form::Punpckldq, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xca}},  // punpckldq xmm9, xmm2
    {Form::Pcmpgtd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xca}},  // pcmpgtd xmm9, xmm2
    {Form::Pand, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xca}},  // pand xmm9, xmm2
    {Form::Pandn, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xca}},  // pandn xmm9, xmm2
    {Form::Por, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xca}},  // por xmm9, xmm2
    {Form::Cmpps, 0, 9, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xca, 0x01}},  // cmpps xmm9, xmm2, 1
    {Form::Cmppd, 0, 9, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xca, 0x01}},  // cmppd xmm9, xmm2, 1
    {Form::Shufps, 0, 9, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xca, 0x01}},  // shufps xmm9, xmm2, 1
    {Form::Pshufd, 0, 9, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xca, 0x01}},  // pshufd xmm9, xmm2, 1
    {Form::Movmskps, 0, 2, 9, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd1}},  // movmskps edx, xmm9
    {Form::Movmskpd, 0, 2, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd1}},  // movmskpd edx, xmm9
    {Form::MovqToXmm, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xca}},  // movq xmm9, rdx
    {Form::MovqFromXmm, 0, 2, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xca}},  // movq rdx, xmm9
    {Form::Cvtsi2sd, 0, 9, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xca}},  // cvtsi2sd xmm9, rdx
    {Form::Cvttsd2si, 0, 2, 9, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd1}},  // cvttsd2si rdx, xmm9
    {Form::Movsd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xd2}},  // movsd xmm10, xmm2
    {Form::Movapd, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xd2}},  // movaps xmm10, xmm2
    {Form::Ucomisd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xd2}},  // ucomisd xmm10, xmm2
    {Form::Cvtsd2ss, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xd2}},  // cvtsd2ss xmm10, xmm2
    {Form::Cvtss2sd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xd2}},  // cvtss2sd xmm10, xmm2
    {Form::Xorpd, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd2}},  // xorps xmm10, xmm2
    {Form::Andpd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xd2}},  // andpd xmm10, xmm2
    {Form::Unpcklpd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xd2}},  // unpcklpd xmm10, xmm2
    {Form::Unpckhpd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xd2}},  // unpckhpd xmm10, xmm2
    {Form::Punpcklqdq, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xd2}},  // punpcklqdq xmm10, xmm2
    {Form::Movhlps, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xd2}},  // movhlps xmm10, xmm2
    {Form::Movlhps, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xd2}},  // movlhps xmm10, xmm2
    {Form::Shufpd, 0, 10, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xd2, 0x01}},  // shufpd xmm10, xmm2, 1
    {Form::Pxor, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd2}},  // xorps xmm10, xmm2
    {Form::Cmpsd, 1, 10, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xd2, 0x01}},  // cmpltsd xmm10, xmm2
    {Form::Roundsd, 0, 10, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xd2, 0x09}},  // roundsd xmm10, xmm2, 9
    {Form::Sd, 88, 10, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xd2}},  // addsd xmm10, xmm2
    {Form::Pd, 89, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xd2}},  // mulpd xmm10, xmm2
    {Form::Ps, 89, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xd2}},  // mulps xmm10, xmm2
    {Form::Cvtps2pd, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xd2}},  // cvtps2pd xmm10, xmm2
    {Form::Unpcklps, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xd2}},  // unpcklps xmm10, xmm2
    {Form::Unpckhps, 0, 10, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xd2}},  // unpckhps xmm10, xmm2
    {Form::Packssdw, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xd2}},  // packssdw xmm10, xmm2
    {Form::Packsswb, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xd2}},  // packsswb xmm10, xmm2
    {Form::Punpcklbw, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xd2}},  // punpcklbw xmm10, xmm2
    {Form::Punpcklwd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xd2}},  // punpcklwd xmm10, xmm2
    {Form::Punpckldq, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xd2}},  // punpckldq xmm10, xmm2
    {Form::Pcmpgtd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xd2}},  // pcmpgtd xmm10, xmm2
    {Form::Pand, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xd2}},  // pand xmm10, xmm2
    {Form::Pandn, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xd2}},  // pandn xmm10, xmm2
    {Form::Por, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xd2}},  // por xmm10, xmm2
    {Form::Cmpps, 0, 10, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xd2, 0x01}},  // cmpps xmm10, xmm2, 1
    {Form::Cmppd, 0, 10, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xd2, 0x01}},  // cmppd xmm10, xmm2, 1
    {Form::Shufps, 0, 10, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xd2, 0x01}},  // shufps xmm10, xmm2, 1
    {Form::Pshufd, 0, 10, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xd2, 0x01}},  // pshufd xmm10, xmm2, 1
    {Form::Movmskps, 0, 2, 10, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd2}},  // movmskps edx, xmm10
    {Form::Movmskpd, 0, 2, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd2}},  // movmskpd edx, xmm10
    {Form::MovqToXmm, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xd2}},  // movq xmm10, rdx
    {Form::MovqFromXmm, 0, 2, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xd2}},  // movq rdx, xmm10
    {Form::Cvtsi2sd, 0, 10, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xd2}},  // cvtsi2sd xmm10, rdx
    {Form::Cvttsd2si, 0, 2, 10, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd2}},  // cvttsd2si rdx, xmm10
    {Form::Movsd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xda}},  // movsd xmm11, xmm2
    {Form::Movapd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xda}},  // movaps xmm11, xmm2
    {Form::Ucomisd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xda}},  // ucomisd xmm11, xmm2
    {Form::Cvtsd2ss, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xda}},  // cvtsd2ss xmm11, xmm2
    {Form::Cvtss2sd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xda}},  // cvtss2sd xmm11, xmm2
    {Form::Xorpd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm2
    {Form::Andpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xda}},  // andpd xmm11, xmm2
    {Form::Unpcklpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xda}},  // unpcklpd xmm11, xmm2
    {Form::Unpckhpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xda}},  // unpckhpd xmm11, xmm2
    {Form::Punpcklqdq, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xda}},  // punpcklqdq xmm11, xmm2
    {Form::Movhlps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xda}},  // movhlps xmm11, xmm2
    {Form::Movlhps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xda}},  // movlhps xmm11, xmm2
    {Form::Shufpd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xda, 0x01}},  // shufpd xmm11, xmm2, 1
    {Form::Pxor, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm2
    {Form::Cmpsd, 1, 11, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmpltsd xmm11, xmm2
    {Form::Roundsd, 0, 11, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xda, 0x09}},  // roundsd xmm11, xmm2, 9
    {Form::Sd, 88, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xda}},  // addsd xmm11, xmm2
    {Form::Pd, 89, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xda}},  // mulpd xmm11, xmm2
    {Form::Ps, 89, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xda}},  // mulps xmm11, xmm2
    {Form::Cvtps2pd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xda}},  // cvtps2pd xmm11, xmm2
    {Form::Unpcklps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xda}},  // unpcklps xmm11, xmm2
    {Form::Unpckhps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xda}},  // unpckhps xmm11, xmm2
    {Form::Packssdw, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xda}},  // packssdw xmm11, xmm2
    {Form::Packsswb, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xda}},  // packsswb xmm11, xmm2
    {Form::Punpcklbw, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xda}},  // punpcklbw xmm11, xmm2
    {Form::Punpcklwd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xda}},  // punpcklwd xmm11, xmm2
    {Form::Punpckldq, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xda}},  // punpckldq xmm11, xmm2
    {Form::Pcmpgtd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xda}},  // pcmpgtd xmm11, xmm2
    {Form::Pand, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xda}},  // pand xmm11, xmm2
    {Form::Pandn, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xda}},  // pandn xmm11, xmm2
    {Form::Por, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xda}},  // por xmm11, xmm2
    {Form::Cmpps, 0, 11, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmpps xmm11, xmm2, 1
    {Form::Cmppd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmppd xmm11, xmm2, 1
    {Form::Shufps, 0, 11, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xda, 0x01}},  // shufps xmm11, xmm2, 1
    {Form::Pshufd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xda, 0x01}},  // pshufd xmm11, xmm2, 1
    {Form::Movmskps, 0, 2, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd3}},  // movmskps edx, xmm11
    {Form::Movmskpd, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd3}},  // movmskpd edx, xmm11
    {Form::MovqToXmm, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xda}},  // movq xmm11, rdx
    {Form::MovqFromXmm, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xda}},  // movq rdx, xmm11
    {Form::Cvtsi2sd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xda}},  // cvtsi2sd xmm11, rdx
    {Form::Cvttsd2si, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd3}},  // cvttsd2si rdx, xmm11
    {Form::Movsd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xe2}},  // movsd xmm12, xmm2
    {Form::Movapd, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xe2}},  // movaps xmm12, xmm2
    {Form::Ucomisd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xe2}},  // ucomisd xmm12, xmm2
    {Form::Cvtsd2ss, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xe2}},  // cvtsd2ss xmm12, xmm2
    {Form::Cvtss2sd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xe2}},  // cvtss2sd xmm12, xmm2
    {Form::Xorpd, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xe2}},  // xorps xmm12, xmm2
    {Form::Andpd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xe2}},  // andpd xmm12, xmm2
    {Form::Unpcklpd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xe2}},  // unpcklpd xmm12, xmm2
    {Form::Unpckhpd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xe2}},  // unpckhpd xmm12, xmm2
    {Form::Punpcklqdq, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xe2}},  // punpcklqdq xmm12, xmm2
    {Form::Movhlps, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xe2}},  // movhlps xmm12, xmm2
    {Form::Movlhps, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xe2}},  // movlhps xmm12, xmm2
    {Form::Shufpd, 0, 12, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xe2, 0x01}},  // shufpd xmm12, xmm2, 1
    {Form::Pxor, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xe2}},  // xorps xmm12, xmm2
    {Form::Cmpsd, 1, 12, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xe2, 0x01}},  // cmpltsd xmm12, xmm2
    {Form::Roundsd, 0, 12, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xe2, 0x09}},  // roundsd xmm12, xmm2, 9
    {Form::Sd, 88, 12, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xe2}},  // addsd xmm12, xmm2
    {Form::Pd, 89, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xe2}},  // mulpd xmm12, xmm2
    {Form::Ps, 89, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xe2}},  // mulps xmm12, xmm2
    {Form::Cvtps2pd, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xe2}},  // cvtps2pd xmm12, xmm2
    {Form::Unpcklps, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xe2}},  // unpcklps xmm12, xmm2
    {Form::Unpckhps, 0, 12, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xe2}},  // unpckhps xmm12, xmm2
    {Form::Packssdw, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xe2}},  // packssdw xmm12, xmm2
    {Form::Packsswb, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xe2}},  // packsswb xmm12, xmm2
    {Form::Punpcklbw, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xe2}},  // punpcklbw xmm12, xmm2
    {Form::Punpcklwd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xe2}},  // punpcklwd xmm12, xmm2
    {Form::Punpckldq, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xe2}},  // punpckldq xmm12, xmm2
    {Form::Pcmpgtd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xe2}},  // pcmpgtd xmm12, xmm2
    {Form::Pand, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xe2}},  // pand xmm12, xmm2
    {Form::Pandn, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xe2}},  // pandn xmm12, xmm2
    {Form::Por, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xe2}},  // por xmm12, xmm2
    {Form::Cmpps, 0, 12, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xe2, 0x01}},  // cmpps xmm12, xmm2, 1
    {Form::Cmppd, 0, 12, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xe2, 0x01}},  // cmppd xmm12, xmm2, 1
    {Form::Shufps, 0, 12, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xe2, 0x01}},  // shufps xmm12, xmm2, 1
    {Form::Pshufd, 0, 12, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xe2, 0x01}},  // pshufd xmm12, xmm2, 1
    {Form::Movmskps, 0, 2, 12, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd4}},  // movmskps edx, xmm12
    {Form::Movmskpd, 0, 2, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd4}},  // movmskpd edx, xmm12
    {Form::MovqToXmm, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xe2}},  // movq xmm12, rdx
    {Form::MovqFromXmm, 0, 2, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xe2}},  // movq rdx, xmm12
    {Form::Cvtsi2sd, 0, 12, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xe2}},  // cvtsi2sd xmm12, rdx
    {Form::Cvttsd2si, 0, 2, 12, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd4}},  // cvttsd2si rdx, xmm12
    {Form::Movsd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xea}},  // movsd xmm13, xmm2
    {Form::Movapd, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xea}},  // movaps xmm13, xmm2
    {Form::Ucomisd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xea}},  // ucomisd xmm13, xmm2
    {Form::Cvtsd2ss, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xea}},  // cvtsd2ss xmm13, xmm2
    {Form::Cvtss2sd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xea}},  // cvtss2sd xmm13, xmm2
    {Form::Xorpd, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xea}},  // xorps xmm13, xmm2
    {Form::Andpd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xea}},  // andpd xmm13, xmm2
    {Form::Unpcklpd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xea}},  // unpcklpd xmm13, xmm2
    {Form::Unpckhpd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xea}},  // unpckhpd xmm13, xmm2
    {Form::Punpcklqdq, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xea}},  // punpcklqdq xmm13, xmm2
    {Form::Movhlps, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xea}},  // movhlps xmm13, xmm2
    {Form::Movlhps, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xea}},  // movlhps xmm13, xmm2
    {Form::Shufpd, 0, 13, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xea, 0x01}},  // shufpd xmm13, xmm2, 1
    {Form::Pxor, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xea}},  // xorps xmm13, xmm2
    {Form::Cmpsd, 1, 13, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xea, 0x01}},  // cmpltsd xmm13, xmm2
    {Form::Roundsd, 0, 13, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xea, 0x09}},  // roundsd xmm13, xmm2, 9
    {Form::Sd, 88, 13, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xea}},  // addsd xmm13, xmm2
    {Form::Pd, 89, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xea}},  // mulpd xmm13, xmm2
    {Form::Ps, 89, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xea}},  // mulps xmm13, xmm2
    {Form::Cvtps2pd, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xea}},  // cvtps2pd xmm13, xmm2
    {Form::Unpcklps, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xea}},  // unpcklps xmm13, xmm2
    {Form::Unpckhps, 0, 13, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xea}},  // unpckhps xmm13, xmm2
    {Form::Packssdw, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xea}},  // packssdw xmm13, xmm2
    {Form::Packsswb, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xea}},  // packsswb xmm13, xmm2
    {Form::Punpcklbw, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xea}},  // punpcklbw xmm13, xmm2
    {Form::Punpcklwd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xea}},  // punpcklwd xmm13, xmm2
    {Form::Punpckldq, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xea}},  // punpckldq xmm13, xmm2
    {Form::Pcmpgtd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xea}},  // pcmpgtd xmm13, xmm2
    {Form::Pand, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xea}},  // pand xmm13, xmm2
    {Form::Pandn, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xea}},  // pandn xmm13, xmm2
    {Form::Por, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xea}},  // por xmm13, xmm2
    {Form::Cmpps, 0, 13, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xea, 0x01}},  // cmpps xmm13, xmm2, 1
    {Form::Cmppd, 0, 13, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xea, 0x01}},  // cmppd xmm13, xmm2, 1
    {Form::Shufps, 0, 13, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xea, 0x01}},  // shufps xmm13, xmm2, 1
    {Form::Pshufd, 0, 13, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xea, 0x01}},  // pshufd xmm13, xmm2, 1
    {Form::Movmskps, 0, 2, 13, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd5}},  // movmskps edx, xmm13
    {Form::Movmskpd, 0, 2, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd5}},  // movmskpd edx, xmm13
    {Form::MovqToXmm, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xea}},  // movq xmm13, rdx
    {Form::MovqFromXmm, 0, 2, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xea}},  // movq rdx, xmm13
    {Form::Cvtsi2sd, 0, 13, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xea}},  // cvtsi2sd xmm13, rdx
    {Form::Cvttsd2si, 0, 2, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd5}},  // cvttsd2si rdx, xmm13
    {Form::Movsd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xf2}},  // movsd xmm14, xmm2
    {Form::Movapd, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xf2}},  // movaps xmm14, xmm2
    {Form::Ucomisd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xf2}},  // ucomisd xmm14, xmm2
    {Form::Cvtsd2ss, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xf2}},  // cvtsd2ss xmm14, xmm2
    {Form::Cvtss2sd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xf2}},  // cvtss2sd xmm14, xmm2
    {Form::Xorpd, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xf2}},  // xorps xmm14, xmm2
    {Form::Andpd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xf2}},  // andpd xmm14, xmm2
    {Form::Unpcklpd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xf2}},  // unpcklpd xmm14, xmm2
    {Form::Unpckhpd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xf2}},  // unpckhpd xmm14, xmm2
    {Form::Punpcklqdq, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xf2}},  // punpcklqdq xmm14, xmm2
    {Form::Movhlps, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xf2}},  // movhlps xmm14, xmm2
    {Form::Movlhps, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xf2}},  // movlhps xmm14, xmm2
    {Form::Shufpd, 0, 14, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xf2, 0x01}},  // shufpd xmm14, xmm2, 1
    {Form::Pxor, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xf2}},  // xorps xmm14, xmm2
    {Form::Cmpsd, 1, 14, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xf2, 0x01}},  // cmpltsd xmm14, xmm2
    {Form::Roundsd, 0, 14, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xf2, 0x09}},  // roundsd xmm14, xmm2, 9
    {Form::Sd, 88, 14, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xf2}},  // addsd xmm14, xmm2
    {Form::Pd, 89, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xf2}},  // mulpd xmm14, xmm2
    {Form::Ps, 89, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xf2}},  // mulps xmm14, xmm2
    {Form::Cvtps2pd, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xf2}},  // cvtps2pd xmm14, xmm2
    {Form::Unpcklps, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xf2}},  // unpcklps xmm14, xmm2
    {Form::Unpckhps, 0, 14, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xf2}},  // unpckhps xmm14, xmm2
    {Form::Packssdw, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xf2}},  // packssdw xmm14, xmm2
    {Form::Packsswb, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xf2}},  // packsswb xmm14, xmm2
    {Form::Punpcklbw, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xf2}},  // punpcklbw xmm14, xmm2
    {Form::Punpcklwd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xf2}},  // punpcklwd xmm14, xmm2
    {Form::Punpckldq, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xf2}},  // punpckldq xmm14, xmm2
    {Form::Pcmpgtd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xf2}},  // pcmpgtd xmm14, xmm2
    {Form::Pand, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xf2}},  // pand xmm14, xmm2
    {Form::Pandn, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xf2}},  // pandn xmm14, xmm2
    {Form::Por, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xf2}},  // por xmm14, xmm2
    {Form::Cmpps, 0, 14, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xf2, 0x01}},  // cmpps xmm14, xmm2, 1
    {Form::Cmppd, 0, 14, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xf2, 0x01}},  // cmppd xmm14, xmm2, 1
    {Form::Shufps, 0, 14, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xf2, 0x01}},  // shufps xmm14, xmm2, 1
    {Form::Pshufd, 0, 14, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xf2, 0x01}},  // pshufd xmm14, xmm2, 1
    {Form::Movmskps, 0, 2, 14, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd6}},  // movmskps edx, xmm14
    {Form::Movmskpd, 0, 2, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd6}},  // movmskpd edx, xmm14
    {Form::MovqToXmm, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xf2}},  // movq xmm14, rdx
    {Form::MovqFromXmm, 0, 2, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xf2}},  // movq rdx, xmm14
    {Form::Cvtsi2sd, 0, 14, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xf2}},  // cvtsi2sd xmm14, rdx
    {Form::Cvttsd2si, 0, 2, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd6}},  // cvttsd2si rdx, xmm14
    {Form::Movsd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xfa}},  // movsd xmm15, xmm2
    {Form::Movapd, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xfa}},  // movaps xmm15, xmm2
    {Form::Ucomisd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xfa}},  // ucomisd xmm15, xmm2
    {Form::Cvtsd2ss, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xfa}},  // cvtsd2ss xmm15, xmm2
    {Form::Cvtss2sd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xfa}},  // cvtss2sd xmm15, xmm2
    {Form::Xorpd, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xfa}},  // xorps xmm15, xmm2
    {Form::Andpd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xfa}},  // andpd xmm15, xmm2
    {Form::Unpcklpd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xfa}},  // unpcklpd xmm15, xmm2
    {Form::Unpckhpd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xfa}},  // unpckhpd xmm15, xmm2
    {Form::Punpcklqdq, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xfa}},  // punpcklqdq xmm15, xmm2
    {Form::Movhlps, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xfa}},  // movhlps xmm15, xmm2
    {Form::Movlhps, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xfa}},  // movlhps xmm15, xmm2
    {Form::Shufpd, 0, 15, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xfa, 0x01}},  // shufpd xmm15, xmm2, 1
    {Form::Pxor, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xfa}},  // xorps xmm15, xmm2
    {Form::Cmpsd, 1, 15, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xfa, 0x01}},  // cmpltsd xmm15, xmm2
    {Form::Roundsd, 0, 15, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xfa, 0x09}},  // roundsd xmm15, xmm2, 9
    {Form::Sd, 88, 15, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xfa}},  // addsd xmm15, xmm2
    {Form::Pd, 89, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xfa}},  // mulpd xmm15, xmm2
    {Form::Ps, 89, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xfa}},  // mulps xmm15, xmm2
    {Form::Cvtps2pd, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xfa}},  // cvtps2pd xmm15, xmm2
    {Form::Unpcklps, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xfa}},  // unpcklps xmm15, xmm2
    {Form::Unpckhps, 0, 15, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xfa}},  // unpckhps xmm15, xmm2
    {Form::Packssdw, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xfa}},  // packssdw xmm15, xmm2
    {Form::Packsswb, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xfa}},  // packsswb xmm15, xmm2
    {Form::Punpcklbw, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xfa}},  // punpcklbw xmm15, xmm2
    {Form::Punpcklwd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xfa}},  // punpcklwd xmm15, xmm2
    {Form::Punpckldq, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xfa}},  // punpckldq xmm15, xmm2
    {Form::Pcmpgtd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xfa}},  // pcmpgtd xmm15, xmm2
    {Form::Pand, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xfa}},  // pand xmm15, xmm2
    {Form::Pandn, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xfa}},  // pandn xmm15, xmm2
    {Form::Por, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xfa}},  // por xmm15, xmm2
    {Form::Cmpps, 0, 15, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xfa, 0x01}},  // cmpps xmm15, xmm2, 1
    {Form::Cmppd, 0, 15, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xfa, 0x01}},  // cmppd xmm15, xmm2, 1
    {Form::Shufps, 0, 15, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xfa, 0x01}},  // shufps xmm15, xmm2, 1
    {Form::Pshufd, 0, 15, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xfa, 0x01}},  // pshufd xmm15, xmm2, 1
    {Form::Movmskps, 0, 2, 15, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd7}},  // movmskps edx, xmm15
    {Form::Movmskpd, 0, 2, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd7}},  // movmskpd edx, xmm15
    {Form::MovqToXmm, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xfa}},  // movq xmm15, rdx
    {Form::MovqFromXmm, 0, 2, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xfa}},  // movq rdx, xmm15
    {Form::Cvtsi2sd, 0, 15, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xfa}},  // cvtsi2sd xmm15, rdx
    {Form::Cvttsd2si, 0, 2, 15, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd7}},  // cvttsd2si rdx, xmm15
    {Form::Movsd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xd8}},  // movsd xmm11, xmm0
    {Form::Movapd, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xd8}},  // movaps xmm11, xmm0
    {Form::Ucomisd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xd8}},  // ucomisd xmm11, xmm0
    {Form::Cvtsd2ss, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xd8}},  // cvtsd2ss xmm11, xmm0
    {Form::Cvtss2sd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xd8}},  // cvtss2sd xmm11, xmm0
    {Form::Xorpd, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd8}},  // xorps xmm11, xmm0
    {Form::Andpd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xd8}},  // andpd xmm11, xmm0
    {Form::Unpcklpd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xd8}},  // unpcklpd xmm11, xmm0
    {Form::Unpckhpd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xd8}},  // unpckhpd xmm11, xmm0
    {Form::Punpcklqdq, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xd8}},  // punpcklqdq xmm11, xmm0
    {Form::Movhlps, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xd8}},  // movhlps xmm11, xmm0
    {Form::Movlhps, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xd8}},  // movlhps xmm11, xmm0
    {Form::Shufpd, 0, 11, 0, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xd8, 0x01}},  // shufpd xmm11, xmm0, 1
    {Form::Pxor, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd8}},  // xorps xmm11, xmm0
    {Form::Cmpsd, 1, 11, 0, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xd8, 0x01}},  // cmpltsd xmm11, xmm0
    {Form::Roundsd, 0, 11, 0, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xd8, 0x09}},  // roundsd xmm11, xmm0, 9
    {Form::Sd, 88, 11, 0, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xd8}},  // addsd xmm11, xmm0
    {Form::Pd, 89, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xd8}},  // mulpd xmm11, xmm0
    {Form::Ps, 89, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xd8}},  // mulps xmm11, xmm0
    {Form::Cvtps2pd, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xd8}},  // cvtps2pd xmm11, xmm0
    {Form::Unpcklps, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xd8}},  // unpcklps xmm11, xmm0
    {Form::Unpckhps, 0, 11, 0, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xd8}},  // unpckhps xmm11, xmm0
    {Form::Packssdw, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xd8}},  // packssdw xmm11, xmm0
    {Form::Packsswb, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xd8}},  // packsswb xmm11, xmm0
    {Form::Punpcklbw, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xd8}},  // punpcklbw xmm11, xmm0
    {Form::Punpcklwd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xd8}},  // punpcklwd xmm11, xmm0
    {Form::Punpckldq, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xd8}},  // punpckldq xmm11, xmm0
    {Form::Pcmpgtd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xd8}},  // pcmpgtd xmm11, xmm0
    {Form::Pand, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xd8}},  // pand xmm11, xmm0
    {Form::Pandn, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xd8}},  // pandn xmm11, xmm0
    {Form::Por, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xd8}},  // por xmm11, xmm0
    {Form::Cmpps, 0, 11, 0, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xd8, 0x01}},  // cmpps xmm11, xmm0, 1
    {Form::Cmppd, 0, 11, 0, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xd8, 0x01}},  // cmppd xmm11, xmm0, 1
    {Form::Shufps, 0, 11, 0, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xd8, 0x01}},  // shufps xmm11, xmm0, 1
    {Form::Pshufd, 0, 11, 0, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xd8, 0x01}},  // pshufd xmm11, xmm0, 1
    {Form::Movmskps, 0, 0, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xc3}},  // movmskps eax, xmm11
    {Form::Movmskpd, 0, 0, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xc3}},  // movmskpd eax, xmm11
    {Form::MovqToXmm, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xd8}},  // movq xmm11, rax
    {Form::MovqFromXmm, 0, 0, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xd8}},  // movq rax, xmm11
    {Form::Cvtsi2sd, 0, 11, 0, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xd8}},  // cvtsi2sd xmm11, rax
    {Form::Cvttsd2si, 0, 0, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xc3}},  // cvttsd2si rax, xmm11
    {Form::Movsd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xd9}},  // movsd xmm11, xmm1
    {Form::Movapd, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xd9}},  // movaps xmm11, xmm1
    {Form::Ucomisd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xd9}},  // ucomisd xmm11, xmm1
    {Form::Cvtsd2ss, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xd9}},  // cvtsd2ss xmm11, xmm1
    {Form::Cvtss2sd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xd9}},  // cvtss2sd xmm11, xmm1
    {Form::Xorpd, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd9}},  // xorps xmm11, xmm1
    {Form::Andpd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xd9}},  // andpd xmm11, xmm1
    {Form::Unpcklpd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xd9}},  // unpcklpd xmm11, xmm1
    {Form::Unpckhpd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xd9}},  // unpckhpd xmm11, xmm1
    {Form::Punpcklqdq, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xd9}},  // punpcklqdq xmm11, xmm1
    {Form::Movhlps, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xd9}},  // movhlps xmm11, xmm1
    {Form::Movlhps, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xd9}},  // movlhps xmm11, xmm1
    {Form::Shufpd, 0, 11, 1, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xd9, 0x01}},  // shufpd xmm11, xmm1, 1
    {Form::Pxor, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xd9}},  // xorps xmm11, xmm1
    {Form::Cmpsd, 1, 11, 1, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xd9, 0x01}},  // cmpltsd xmm11, xmm1
    {Form::Roundsd, 0, 11, 1, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xd9, 0x09}},  // roundsd xmm11, xmm1, 9
    {Form::Sd, 88, 11, 1, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xd9}},  // addsd xmm11, xmm1
    {Form::Pd, 89, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xd9}},  // mulpd xmm11, xmm1
    {Form::Ps, 89, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xd9}},  // mulps xmm11, xmm1
    {Form::Cvtps2pd, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xd9}},  // cvtps2pd xmm11, xmm1
    {Form::Unpcklps, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xd9}},  // unpcklps xmm11, xmm1
    {Form::Unpckhps, 0, 11, 1, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xd9}},  // unpckhps xmm11, xmm1
    {Form::Packssdw, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xd9}},  // packssdw xmm11, xmm1
    {Form::Packsswb, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xd9}},  // packsswb xmm11, xmm1
    {Form::Punpcklbw, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xd9}},  // punpcklbw xmm11, xmm1
    {Form::Punpcklwd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xd9}},  // punpcklwd xmm11, xmm1
    {Form::Punpckldq, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xd9}},  // punpckldq xmm11, xmm1
    {Form::Pcmpgtd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xd9}},  // pcmpgtd xmm11, xmm1
    {Form::Pand, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xd9}},  // pand xmm11, xmm1
    {Form::Pandn, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xd9}},  // pandn xmm11, xmm1
    {Form::Por, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xd9}},  // por xmm11, xmm1
    {Form::Cmpps, 0, 11, 1, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xd9, 0x01}},  // cmpps xmm11, xmm1, 1
    {Form::Cmppd, 0, 11, 1, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xd9, 0x01}},  // cmppd xmm11, xmm1, 1
    {Form::Shufps, 0, 11, 1, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xd9, 0x01}},  // shufps xmm11, xmm1, 1
    {Form::Pshufd, 0, 11, 1, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xd9, 0x01}},  // pshufd xmm11, xmm1, 1
    {Form::Movmskps, 0, 1, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xcb}},  // movmskps ecx, xmm11
    {Form::Movmskpd, 0, 1, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xcb}},  // movmskpd ecx, xmm11
    {Form::MovqToXmm, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xd9}},  // movq xmm11, rcx
    {Form::MovqFromXmm, 0, 1, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xd9}},  // movq rcx, xmm11
    {Form::Cvtsi2sd, 0, 11, 1, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xd9}},  // cvtsi2sd xmm11, rcx
    {Form::Cvttsd2si, 0, 1, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xcb}},  // cvttsd2si rcx, xmm11
    {Form::Movsd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xda}},  // movsd xmm11, xmm2
    {Form::Movapd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xda}},  // movaps xmm11, xmm2
    {Form::Ucomisd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xda}},  // ucomisd xmm11, xmm2
    {Form::Cvtsd2ss, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xda}},  // cvtsd2ss xmm11, xmm2
    {Form::Cvtss2sd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xda}},  // cvtss2sd xmm11, xmm2
    {Form::Xorpd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm2
    {Form::Andpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xda}},  // andpd xmm11, xmm2
    {Form::Unpcklpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xda}},  // unpcklpd xmm11, xmm2
    {Form::Unpckhpd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xda}},  // unpckhpd xmm11, xmm2
    {Form::Punpcklqdq, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xda}},  // punpcklqdq xmm11, xmm2
    {Form::Movhlps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xda}},  // movhlps xmm11, xmm2
    {Form::Movlhps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xda}},  // movlhps xmm11, xmm2
    {Form::Shufpd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xda, 0x01}},  // shufpd xmm11, xmm2, 1
    {Form::Pxor, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm2
    {Form::Cmpsd, 1, 11, 2, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmpltsd xmm11, xmm2
    {Form::Roundsd, 0, 11, 2, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xda, 0x09}},  // roundsd xmm11, xmm2, 9
    {Form::Sd, 88, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xda}},  // addsd xmm11, xmm2
    {Form::Pd, 89, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xda}},  // mulpd xmm11, xmm2
    {Form::Ps, 89, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xda}},  // mulps xmm11, xmm2
    {Form::Cvtps2pd, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xda}},  // cvtps2pd xmm11, xmm2
    {Form::Unpcklps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xda}},  // unpcklps xmm11, xmm2
    {Form::Unpckhps, 0, 11, 2, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xda}},  // unpckhps xmm11, xmm2
    {Form::Packssdw, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xda}},  // packssdw xmm11, xmm2
    {Form::Packsswb, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xda}},  // packsswb xmm11, xmm2
    {Form::Punpcklbw, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xda}},  // punpcklbw xmm11, xmm2
    {Form::Punpcklwd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xda}},  // punpcklwd xmm11, xmm2
    {Form::Punpckldq, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xda}},  // punpckldq xmm11, xmm2
    {Form::Pcmpgtd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xda}},  // pcmpgtd xmm11, xmm2
    {Form::Pand, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xda}},  // pand xmm11, xmm2
    {Form::Pandn, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xda}},  // pandn xmm11, xmm2
    {Form::Por, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xda}},  // por xmm11, xmm2
    {Form::Cmpps, 0, 11, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmpps xmm11, xmm2, 1
    {Form::Cmppd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xda, 0x01}},  // cmppd xmm11, xmm2, 1
    {Form::Shufps, 0, 11, 2, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xda, 0x01}},  // shufps xmm11, xmm2, 1
    {Form::Pshufd, 0, 11, 2, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xda, 0x01}},  // pshufd xmm11, xmm2, 1
    {Form::Movmskps, 0, 2, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xd3}},  // movmskps edx, xmm11
    {Form::Movmskpd, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xd3}},  // movmskpd edx, xmm11
    {Form::MovqToXmm, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xda}},  // movq xmm11, rdx
    {Form::MovqFromXmm, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xda}},  // movq rdx, xmm11
    {Form::Cvtsi2sd, 0, 11, 2, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xda}},  // cvtsi2sd xmm11, rdx
    {Form::Cvttsd2si, 0, 2, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xd3}},  // cvttsd2si rdx, xmm11
    {Form::Movsd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xdb}},  // movsd xmm11, xmm3
    {Form::Movapd, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xdb}},  // movaps xmm11, xmm3
    {Form::Ucomisd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xdb}},  // ucomisd xmm11, xmm3
    {Form::Cvtsd2ss, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xdb}},  // cvtsd2ss xmm11, xmm3
    {Form::Cvtss2sd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xdb}},  // cvtss2sd xmm11, xmm3
    {Form::Xorpd, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdb}},  // xorps xmm11, xmm3
    {Form::Andpd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xdb}},  // andpd xmm11, xmm3
    {Form::Unpcklpd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xdb}},  // unpcklpd xmm11, xmm3
    {Form::Unpckhpd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xdb}},  // unpckhpd xmm11, xmm3
    {Form::Punpcklqdq, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xdb}},  // punpcklqdq xmm11, xmm3
    {Form::Movhlps, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xdb}},  // movhlps xmm11, xmm3
    {Form::Movlhps, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xdb}},  // movlhps xmm11, xmm3
    {Form::Shufpd, 0, 11, 3, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xdb, 0x01}},  // shufpd xmm11, xmm3, 1
    {Form::Pxor, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdb}},  // xorps xmm11, xmm3
    {Form::Cmpsd, 1, 11, 3, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xdb, 0x01}},  // cmpltsd xmm11, xmm3
    {Form::Roundsd, 0, 11, 3, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xdb, 0x09}},  // roundsd xmm11, xmm3, 9
    {Form::Sd, 88, 11, 3, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xdb}},  // addsd xmm11, xmm3
    {Form::Pd, 89, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xdb}},  // mulpd xmm11, xmm3
    {Form::Ps, 89, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xdb}},  // mulps xmm11, xmm3
    {Form::Cvtps2pd, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xdb}},  // cvtps2pd xmm11, xmm3
    {Form::Unpcklps, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xdb}},  // unpcklps xmm11, xmm3
    {Form::Unpckhps, 0, 11, 3, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xdb}},  // unpckhps xmm11, xmm3
    {Form::Packssdw, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xdb}},  // packssdw xmm11, xmm3
    {Form::Packsswb, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xdb}},  // packsswb xmm11, xmm3
    {Form::Punpcklbw, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xdb}},  // punpcklbw xmm11, xmm3
    {Form::Punpcklwd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xdb}},  // punpcklwd xmm11, xmm3
    {Form::Punpckldq, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xdb}},  // punpckldq xmm11, xmm3
    {Form::Pcmpgtd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xdb}},  // pcmpgtd xmm11, xmm3
    {Form::Pand, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xdb}},  // pand xmm11, xmm3
    {Form::Pandn, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xdb}},  // pandn xmm11, xmm3
    {Form::Por, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xdb}},  // por xmm11, xmm3
    {Form::Cmpps, 0, 11, 3, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xdb, 0x01}},  // cmpps xmm11, xmm3, 1
    {Form::Cmppd, 0, 11, 3, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xdb, 0x01}},  // cmppd xmm11, xmm3, 1
    {Form::Shufps, 0, 11, 3, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xdb, 0x01}},  // shufps xmm11, xmm3, 1
    {Form::Pshufd, 0, 11, 3, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xdb, 0x01}},  // pshufd xmm11, xmm3, 1
    {Form::Movmskps, 0, 3, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xdb}},  // movmskps ebx, xmm11
    {Form::Movmskpd, 0, 3, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xdb}},  // movmskpd ebx, xmm11
    {Form::MovqToXmm, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xdb}},  // movq xmm11, rbx
    {Form::MovqFromXmm, 0, 3, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xdb}},  // movq rbx, xmm11
    {Form::Cvtsi2sd, 0, 11, 3, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xdb}},  // cvtsi2sd xmm11, rbx
    {Form::Cvttsd2si, 0, 3, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xdb}},  // cvttsd2si rbx, xmm11
    {Form::Movsd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xdc}},  // movsd xmm11, xmm4
    {Form::Movapd, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xdc}},  // movaps xmm11, xmm4
    {Form::Ucomisd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xdc}},  // ucomisd xmm11, xmm4
    {Form::Cvtsd2ss, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xdc}},  // cvtsd2ss xmm11, xmm4
    {Form::Cvtss2sd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xdc}},  // cvtss2sd xmm11, xmm4
    {Form::Xorpd, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdc}},  // xorps xmm11, xmm4
    {Form::Andpd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xdc}},  // andpd xmm11, xmm4
    {Form::Unpcklpd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xdc}},  // unpcklpd xmm11, xmm4
    {Form::Unpckhpd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xdc}},  // unpckhpd xmm11, xmm4
    {Form::Punpcklqdq, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xdc}},  // punpcklqdq xmm11, xmm4
    {Form::Movhlps, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xdc}},  // movhlps xmm11, xmm4
    {Form::Movlhps, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xdc}},  // movlhps xmm11, xmm4
    {Form::Shufpd, 0, 11, 4, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xdc, 0x01}},  // shufpd xmm11, xmm4, 1
    {Form::Pxor, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdc}},  // xorps xmm11, xmm4
    {Form::Cmpsd, 1, 11, 4, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xdc, 0x01}},  // cmpltsd xmm11, xmm4
    {Form::Roundsd, 0, 11, 4, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xdc, 0x09}},  // roundsd xmm11, xmm4, 9
    {Form::Sd, 88, 11, 4, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xdc}},  // addsd xmm11, xmm4
    {Form::Pd, 89, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xdc}},  // mulpd xmm11, xmm4
    {Form::Ps, 89, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xdc}},  // mulps xmm11, xmm4
    {Form::Cvtps2pd, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xdc}},  // cvtps2pd xmm11, xmm4
    {Form::Unpcklps, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xdc}},  // unpcklps xmm11, xmm4
    {Form::Unpckhps, 0, 11, 4, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xdc}},  // unpckhps xmm11, xmm4
    {Form::Packssdw, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xdc}},  // packssdw xmm11, xmm4
    {Form::Packsswb, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xdc}},  // packsswb xmm11, xmm4
    {Form::Punpcklbw, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xdc}},  // punpcklbw xmm11, xmm4
    {Form::Punpcklwd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xdc}},  // punpcklwd xmm11, xmm4
    {Form::Punpckldq, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xdc}},  // punpckldq xmm11, xmm4
    {Form::Pcmpgtd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xdc}},  // pcmpgtd xmm11, xmm4
    {Form::Pand, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xdc}},  // pand xmm11, xmm4
    {Form::Pandn, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xdc}},  // pandn xmm11, xmm4
    {Form::Por, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xdc}},  // por xmm11, xmm4
    {Form::Cmpps, 0, 11, 4, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xdc, 0x01}},  // cmpps xmm11, xmm4, 1
    {Form::Cmppd, 0, 11, 4, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xdc, 0x01}},  // cmppd xmm11, xmm4, 1
    {Form::Shufps, 0, 11, 4, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xdc, 0x01}},  // shufps xmm11, xmm4, 1
    {Form::Pshufd, 0, 11, 4, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xdc, 0x01}},  // pshufd xmm11, xmm4, 1
    {Form::Movmskps, 0, 4, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xe3}},  // movmskps esp, xmm11
    {Form::Movmskpd, 0, 4, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xe3}},  // movmskpd esp, xmm11
    {Form::MovqToXmm, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xdc}},  // movq xmm11, rsp
    {Form::MovqFromXmm, 0, 4, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xdc}},  // movq rsp, xmm11
    {Form::Cvtsi2sd, 0, 11, 4, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xdc}},  // cvtsi2sd xmm11, rsp
    {Form::Cvttsd2si, 0, 4, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xe3}},  // cvttsd2si rsp, xmm11
    {Form::Movsd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xdd}},  // movsd xmm11, xmm5
    {Form::Movapd, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xdd}},  // movaps xmm11, xmm5
    {Form::Ucomisd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xdd}},  // ucomisd xmm11, xmm5
    {Form::Cvtsd2ss, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xdd}},  // cvtsd2ss xmm11, xmm5
    {Form::Cvtss2sd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xdd}},  // cvtss2sd xmm11, xmm5
    {Form::Xorpd, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdd}},  // xorps xmm11, xmm5
    {Form::Andpd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xdd}},  // andpd xmm11, xmm5
    {Form::Unpcklpd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xdd}},  // unpcklpd xmm11, xmm5
    {Form::Unpckhpd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xdd}},  // unpckhpd xmm11, xmm5
    {Form::Punpcklqdq, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xdd}},  // punpcklqdq xmm11, xmm5
    {Form::Movhlps, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xdd}},  // movhlps xmm11, xmm5
    {Form::Movlhps, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xdd}},  // movlhps xmm11, xmm5
    {Form::Shufpd, 0, 11, 5, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xdd, 0x01}},  // shufpd xmm11, xmm5, 1
    {Form::Pxor, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdd}},  // xorps xmm11, xmm5
    {Form::Cmpsd, 1, 11, 5, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xdd, 0x01}},  // cmpltsd xmm11, xmm5
    {Form::Roundsd, 0, 11, 5, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xdd, 0x09}},  // roundsd xmm11, xmm5, 9
    {Form::Sd, 88, 11, 5, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xdd}},  // addsd xmm11, xmm5
    {Form::Pd, 89, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xdd}},  // mulpd xmm11, xmm5
    {Form::Ps, 89, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xdd}},  // mulps xmm11, xmm5
    {Form::Cvtps2pd, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xdd}},  // cvtps2pd xmm11, xmm5
    {Form::Unpcklps, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xdd}},  // unpcklps xmm11, xmm5
    {Form::Unpckhps, 0, 11, 5, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xdd}},  // unpckhps xmm11, xmm5
    {Form::Packssdw, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xdd}},  // packssdw xmm11, xmm5
    {Form::Packsswb, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xdd}},  // packsswb xmm11, xmm5
    {Form::Punpcklbw, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xdd}},  // punpcklbw xmm11, xmm5
    {Form::Punpcklwd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xdd}},  // punpcklwd xmm11, xmm5
    {Form::Punpckldq, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xdd}},  // punpckldq xmm11, xmm5
    {Form::Pcmpgtd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xdd}},  // pcmpgtd xmm11, xmm5
    {Form::Pand, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xdd}},  // pand xmm11, xmm5
    {Form::Pandn, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xdd}},  // pandn xmm11, xmm5
    {Form::Por, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xdd}},  // por xmm11, xmm5
    {Form::Cmpps, 0, 11, 5, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xdd, 0x01}},  // cmpps xmm11, xmm5, 1
    {Form::Cmppd, 0, 11, 5, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xdd, 0x01}},  // cmppd xmm11, xmm5, 1
    {Form::Shufps, 0, 11, 5, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xdd, 0x01}},  // shufps xmm11, xmm5, 1
    {Form::Pshufd, 0, 11, 5, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xdd, 0x01}},  // pshufd xmm11, xmm5, 1
    {Form::Movmskps, 0, 5, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xeb}},  // movmskps ebp, xmm11
    {Form::Movmskpd, 0, 5, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xeb}},  // movmskpd ebp, xmm11
    {Form::MovqToXmm, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xdd}},  // movq xmm11, rbp
    {Form::MovqFromXmm, 0, 5, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xdd}},  // movq rbp, xmm11
    {Form::Cvtsi2sd, 0, 11, 5, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xdd}},  // cvtsi2sd xmm11, rbp
    {Form::Cvttsd2si, 0, 5, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xeb}},  // cvttsd2si rbp, xmm11
    {Form::Movsd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xde}},  // movsd xmm11, xmm6
    {Form::Movapd, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xde}},  // movaps xmm11, xmm6
    {Form::Ucomisd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xde}},  // ucomisd xmm11, xmm6
    {Form::Cvtsd2ss, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xde}},  // cvtsd2ss xmm11, xmm6
    {Form::Cvtss2sd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xde}},  // cvtss2sd xmm11, xmm6
    {Form::Xorpd, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xde}},  // xorps xmm11, xmm6
    {Form::Andpd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xde}},  // andpd xmm11, xmm6
    {Form::Unpcklpd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xde}},  // unpcklpd xmm11, xmm6
    {Form::Unpckhpd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xde}},  // unpckhpd xmm11, xmm6
    {Form::Punpcklqdq, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xde}},  // punpcklqdq xmm11, xmm6
    {Form::Movhlps, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xde}},  // movhlps xmm11, xmm6
    {Form::Movlhps, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xde}},  // movlhps xmm11, xmm6
    {Form::Shufpd, 0, 11, 6, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xde, 0x01}},  // shufpd xmm11, xmm6, 1
    {Form::Pxor, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xde}},  // xorps xmm11, xmm6
    {Form::Cmpsd, 1, 11, 6, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xde, 0x01}},  // cmpltsd xmm11, xmm6
    {Form::Roundsd, 0, 11, 6, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xde, 0x09}},  // roundsd xmm11, xmm6, 9
    {Form::Sd, 88, 11, 6, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xde}},  // addsd xmm11, xmm6
    {Form::Pd, 89, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xde}},  // mulpd xmm11, xmm6
    {Form::Ps, 89, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xde}},  // mulps xmm11, xmm6
    {Form::Cvtps2pd, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xde}},  // cvtps2pd xmm11, xmm6
    {Form::Unpcklps, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xde}},  // unpcklps xmm11, xmm6
    {Form::Unpckhps, 0, 11, 6, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xde}},  // unpckhps xmm11, xmm6
    {Form::Packssdw, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xde}},  // packssdw xmm11, xmm6
    {Form::Packsswb, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xde}},  // packsswb xmm11, xmm6
    {Form::Punpcklbw, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xde}},  // punpcklbw xmm11, xmm6
    {Form::Punpcklwd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xde}},  // punpcklwd xmm11, xmm6
    {Form::Punpckldq, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xde}},  // punpckldq xmm11, xmm6
    {Form::Pcmpgtd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xde}},  // pcmpgtd xmm11, xmm6
    {Form::Pand, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xde}},  // pand xmm11, xmm6
    {Form::Pandn, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xde}},  // pandn xmm11, xmm6
    {Form::Por, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xde}},  // por xmm11, xmm6
    {Form::Cmpps, 0, 11, 6, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xde, 0x01}},  // cmpps xmm11, xmm6, 1
    {Form::Cmppd, 0, 11, 6, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xde, 0x01}},  // cmppd xmm11, xmm6, 1
    {Form::Shufps, 0, 11, 6, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xde, 0x01}},  // shufps xmm11, xmm6, 1
    {Form::Pshufd, 0, 11, 6, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xde, 0x01}},  // pshufd xmm11, xmm6, 1
    {Form::Movmskps, 0, 6, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xf3}},  // movmskps esi, xmm11
    {Form::Movmskpd, 0, 6, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xf3}},  // movmskpd esi, xmm11
    {Form::MovqToXmm, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xde}},  // movq xmm11, rsi
    {Form::MovqFromXmm, 0, 6, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xde}},  // movq rsi, xmm11
    {Form::Cvtsi2sd, 0, 11, 6, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xde}},  // cvtsi2sd xmm11, rsi
    {Form::Cvttsd2si, 0, 6, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xf3}},  // cvttsd2si rsi, xmm11
    {Form::Movsd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0xdf}},  // movsd xmm11, xmm7
    {Form::Movapd, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0xdf}},  // movaps xmm11, xmm7
    {Form::Ucomisd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0xdf}},  // ucomisd xmm11, xmm7
    {Form::Cvtsd2ss, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5a, 0xdf}},  // cvtsd2ss xmm11, xmm7
    {Form::Cvtss2sd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0xf3, 0x44, 0x0f, 0x5a, 0xdf}},  // cvtss2sd xmm11, xmm7
    {Form::Xorpd, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdf}},  // xorps xmm11, xmm7
    {Form::Andpd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0xdf}},  // andpd xmm11, xmm7
    {Form::Unpcklpd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x14, 0xdf}},  // unpcklpd xmm11, xmm7
    {Form::Unpckhpd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x15, 0xdf}},  // unpckhpd xmm11, xmm7
    {Form::Punpcklqdq, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6c, 0xdf}},  // punpcklqdq xmm11, xmm7
    {Form::Movhlps, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x12, 0xdf}},  // movhlps xmm11, xmm7
    {Form::Movlhps, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x16, 0xdf}},  // movlhps xmm11, xmm7
    {Form::Shufpd, 0, 11, 7, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc6, 0xdf, 0x01}},  // shufpd xmm11, xmm7, 1
    {Form::Pxor, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0xdf}},  // xorps xmm11, xmm7
    {Form::Cmpsd, 1, 11, 7, 255, 255, 1, 0, 0, 6, {0xf2, 0x44, 0x0f, 0xc2, 0xdf, 0x01}},  // cmpltsd xmm11, xmm7
    {Form::Roundsd, 0, 11, 7, 255, 255, 1, 0, 9, 7, {0x66, 0x44, 0x0f, 0x3a, 0x0b, 0xdf, 0x09}},  // roundsd xmm11, xmm7, 9
    {Form::Sd, 88, 11, 7, 255, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0xdf}},  // addsd xmm11, xmm7
    {Form::Pd, 89, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x59, 0xdf}},  // mulpd xmm11, xmm7
    {Form::Ps, 89, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x59, 0xdf}},  // mulps xmm11, xmm7
    {Form::Cvtps2pd, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x5a, 0xdf}},  // cvtps2pd xmm11, xmm7
    {Form::Unpcklps, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x14, 0xdf}},  // unpcklps xmm11, xmm7
    {Form::Unpckhps, 0, 11, 7, 255, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x15, 0xdf}},  // unpckhps xmm11, xmm7
    {Form::Packssdw, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x6b, 0xdf}},  // packssdw xmm11, xmm7
    {Form::Packsswb, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x63, 0xdf}},  // packsswb xmm11, xmm7
    {Form::Punpcklbw, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x60, 0xdf}},  // punpcklbw xmm11, xmm7
    {Form::Punpcklwd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x61, 0xdf}},  // punpcklwd xmm11, xmm7
    {Form::Punpckldq, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x62, 0xdf}},  // punpckldq xmm11, xmm7
    {Form::Pcmpgtd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x66, 0xdf}},  // pcmpgtd xmm11, xmm7
    {Form::Pand, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdb, 0xdf}},  // pand xmm11, xmm7
    {Form::Pandn, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xdf, 0xdf}},  // pandn xmm11, xmm7
    {Form::Por, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0xeb, 0xdf}},  // por xmm11, xmm7
    {Form::Cmpps, 0, 11, 7, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc2, 0xdf, 0x01}},  // cmpps xmm11, xmm7, 1
    {Form::Cmppd, 0, 11, 7, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0xc2, 0xdf, 0x01}},  // cmppd xmm11, xmm7, 1
    {Form::Shufps, 0, 11, 7, 255, 255, 1, 0, 1, 5, {0x44, 0x0f, 0xc6, 0xdf, 0x01}},  // shufps xmm11, xmm7, 1
    {Form::Pshufd, 0, 11, 7, 255, 255, 1, 0, 1, 6, {0x66, 0x44, 0x0f, 0x70, 0xdf, 0x01}},  // pshufd xmm11, xmm7, 1
    {Form::Movmskps, 0, 7, 11, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x50, 0xfb}},  // movmskps edi, xmm11
    {Form::Movmskpd, 0, 7, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x50, 0xfb}},  // movmskpd edi, xmm11
    {Form::MovqToXmm, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x6e, 0xdf}},  // movq xmm11, rdi
    {Form::MovqFromXmm, 0, 7, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4c, 0x0f, 0x7e, 0xdf}},  // movq rdi, xmm11
    {Form::Cvtsi2sd, 0, 11, 7, 255, 255, 1, 0, 0, 5, {0xf2, 0x4c, 0x0f, 0x2a, 0xdf}},  // cvtsi2sd xmm11, rdi
    {Form::Cvttsd2si, 0, 7, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x49, 0x0f, 0x2c, 0xfb}},  // cvttsd2si rdi, xmm11
    {Form::Movsd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xd8}},  // movsd xmm11, xmm8
    {Form::Movapd, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xd8}},  // movaps xmm11, xmm8
    {Form::Ucomisd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xd8}},  // ucomisd xmm11, xmm8
    {Form::Cvtsd2ss, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xd8}},  // cvtsd2ss xmm11, xmm8
    {Form::Cvtss2sd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xd8}},  // cvtss2sd xmm11, xmm8
    {Form::Xorpd, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xd8}},  // xorps xmm11, xmm8
    {Form::Andpd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xd8}},  // andpd xmm11, xmm8
    {Form::Unpcklpd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xd8}},  // unpcklpd xmm11, xmm8
    {Form::Unpckhpd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xd8}},  // unpckhpd xmm11, xmm8
    {Form::Punpcklqdq, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xd8}},  // punpcklqdq xmm11, xmm8
    {Form::Movhlps, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xd8}},  // movhlps xmm11, xmm8
    {Form::Movlhps, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xd8}},  // movlhps xmm11, xmm8
    {Form::Shufpd, 0, 11, 8, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xd8, 0x01}},  // shufpd xmm11, xmm8, 1
    {Form::Pxor, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xd8}},  // xorps xmm11, xmm8
    {Form::Cmpsd, 1, 11, 8, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xd8, 0x01}},  // cmpltsd xmm11, xmm8
    {Form::Roundsd, 0, 11, 8, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xd8, 0x09}},  // roundsd xmm11, xmm8, 9
    {Form::Sd, 88, 11, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xd8}},  // addsd xmm11, xmm8
    {Form::Pd, 89, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xd8}},  // mulpd xmm11, xmm8
    {Form::Ps, 89, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xd8}},  // mulps xmm11, xmm8
    {Form::Cvtps2pd, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xd8}},  // cvtps2pd xmm11, xmm8
    {Form::Unpcklps, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xd8}},  // unpcklps xmm11, xmm8
    {Form::Unpckhps, 0, 11, 8, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xd8}},  // unpckhps xmm11, xmm8
    {Form::Packssdw, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xd8}},  // packssdw xmm11, xmm8
    {Form::Packsswb, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xd8}},  // packsswb xmm11, xmm8
    {Form::Punpcklbw, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xd8}},  // punpcklbw xmm11, xmm8
    {Form::Punpcklwd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xd8}},  // punpcklwd xmm11, xmm8
    {Form::Punpckldq, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xd8}},  // punpckldq xmm11, xmm8
    {Form::Pcmpgtd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xd8}},  // pcmpgtd xmm11, xmm8
    {Form::Pand, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xd8}},  // pand xmm11, xmm8
    {Form::Pandn, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xd8}},  // pandn xmm11, xmm8
    {Form::Por, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xd8}},  // por xmm11, xmm8
    {Form::Cmpps, 0, 11, 8, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xd8, 0x01}},  // cmpps xmm11, xmm8, 1
    {Form::Cmppd, 0, 11, 8, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xd8, 0x01}},  // cmppd xmm11, xmm8, 1
    {Form::Shufps, 0, 11, 8, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xd8, 0x01}},  // shufps xmm11, xmm8, 1
    {Form::Pshufd, 0, 11, 8, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xd8, 0x01}},  // pshufd xmm11, xmm8, 1
    {Form::Movmskps, 0, 8, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xc3}},  // movmskps r8d, xmm11
    {Form::Movmskpd, 0, 8, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xc3}},  // movmskpd r8d, xmm11
    {Form::MovqToXmm, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xd8}},  // movq xmm11, r8
    {Form::MovqFromXmm, 0, 8, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xd8}},  // movq r8, xmm11
    {Form::Cvtsi2sd, 0, 11, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xd8}},  // cvtsi2sd xmm11, r8
    {Form::Cvttsd2si, 0, 8, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xc3}},  // cvttsd2si r8, xmm11
    {Form::Movsd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xd9}},  // movsd xmm11, xmm9
    {Form::Movapd, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xd9}},  // movaps xmm11, xmm9
    {Form::Ucomisd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xd9}},  // ucomisd xmm11, xmm9
    {Form::Cvtsd2ss, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xd9}},  // cvtsd2ss xmm11, xmm9
    {Form::Cvtss2sd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xd9}},  // cvtss2sd xmm11, xmm9
    {Form::Xorpd, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xd9}},  // xorps xmm11, xmm9
    {Form::Andpd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xd9}},  // andpd xmm11, xmm9
    {Form::Unpcklpd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xd9}},  // unpcklpd xmm11, xmm9
    {Form::Unpckhpd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xd9}},  // unpckhpd xmm11, xmm9
    {Form::Punpcklqdq, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xd9}},  // punpcklqdq xmm11, xmm9
    {Form::Movhlps, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xd9}},  // movhlps xmm11, xmm9
    {Form::Movlhps, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xd9}},  // movlhps xmm11, xmm9
    {Form::Shufpd, 0, 11, 9, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xd9, 0x01}},  // shufpd xmm11, xmm9, 1
    {Form::Pxor, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xd9}},  // xorps xmm11, xmm9
    {Form::Cmpsd, 1, 11, 9, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xd9, 0x01}},  // cmpltsd xmm11, xmm9
    {Form::Roundsd, 0, 11, 9, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xd9, 0x09}},  // roundsd xmm11, xmm9, 9
    {Form::Sd, 88, 11, 9, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xd9}},  // addsd xmm11, xmm9
    {Form::Pd, 89, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xd9}},  // mulpd xmm11, xmm9
    {Form::Ps, 89, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xd9}},  // mulps xmm11, xmm9
    {Form::Cvtps2pd, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xd9}},  // cvtps2pd xmm11, xmm9
    {Form::Unpcklps, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xd9}},  // unpcklps xmm11, xmm9
    {Form::Unpckhps, 0, 11, 9, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xd9}},  // unpckhps xmm11, xmm9
    {Form::Packssdw, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xd9}},  // packssdw xmm11, xmm9
    {Form::Packsswb, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xd9}},  // packsswb xmm11, xmm9
    {Form::Punpcklbw, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xd9}},  // punpcklbw xmm11, xmm9
    {Form::Punpcklwd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xd9}},  // punpcklwd xmm11, xmm9
    {Form::Punpckldq, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xd9}},  // punpckldq xmm11, xmm9
    {Form::Pcmpgtd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xd9}},  // pcmpgtd xmm11, xmm9
    {Form::Pand, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xd9}},  // pand xmm11, xmm9
    {Form::Pandn, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xd9}},  // pandn xmm11, xmm9
    {Form::Por, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xd9}},  // por xmm11, xmm9
    {Form::Cmpps, 0, 11, 9, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xd9, 0x01}},  // cmpps xmm11, xmm9, 1
    {Form::Cmppd, 0, 11, 9, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xd9, 0x01}},  // cmppd xmm11, xmm9, 1
    {Form::Shufps, 0, 11, 9, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xd9, 0x01}},  // shufps xmm11, xmm9, 1
    {Form::Pshufd, 0, 11, 9, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xd9, 0x01}},  // pshufd xmm11, xmm9, 1
    {Form::Movmskps, 0, 9, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xcb}},  // movmskps r9d, xmm11
    {Form::Movmskpd, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xcb}},  // movmskpd r9d, xmm11
    {Form::MovqToXmm, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xd9}},  // movq xmm11, r9
    {Form::MovqFromXmm, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xd9}},  // movq r9, xmm11
    {Form::Cvtsi2sd, 0, 11, 9, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xd9}},  // cvtsi2sd xmm11, r9
    {Form::Cvttsd2si, 0, 9, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xcb}},  // cvttsd2si r9, xmm11
    {Form::Movsd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xda}},  // movsd xmm11, xmm10
    {Form::Movapd, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xda}},  // movaps xmm11, xmm10
    {Form::Ucomisd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xda}},  // ucomisd xmm11, xmm10
    {Form::Cvtsd2ss, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xda}},  // cvtsd2ss xmm11, xmm10
    {Form::Cvtss2sd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xda}},  // cvtss2sd xmm11, xmm10
    {Form::Xorpd, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm10
    {Form::Andpd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xda}},  // andpd xmm11, xmm10
    {Form::Unpcklpd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xda}},  // unpcklpd xmm11, xmm10
    {Form::Unpckhpd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xda}},  // unpckhpd xmm11, xmm10
    {Form::Punpcklqdq, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xda}},  // punpcklqdq xmm11, xmm10
    {Form::Movhlps, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xda}},  // movhlps xmm11, xmm10
    {Form::Movlhps, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xda}},  // movlhps xmm11, xmm10
    {Form::Shufpd, 0, 11, 10, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xda, 0x01}},  // shufpd xmm11, xmm10, 1
    {Form::Pxor, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xda}},  // xorps xmm11, xmm10
    {Form::Cmpsd, 1, 11, 10, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xda, 0x01}},  // cmpltsd xmm11, xmm10
    {Form::Roundsd, 0, 11, 10, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xda, 0x09}},  // roundsd xmm11, xmm10, 9
    {Form::Sd, 88, 11, 10, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xda}},  // addsd xmm11, xmm10
    {Form::Pd, 89, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xda}},  // mulpd xmm11, xmm10
    {Form::Ps, 89, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xda}},  // mulps xmm11, xmm10
    {Form::Cvtps2pd, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xda}},  // cvtps2pd xmm11, xmm10
    {Form::Unpcklps, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xda}},  // unpcklps xmm11, xmm10
    {Form::Unpckhps, 0, 11, 10, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xda}},  // unpckhps xmm11, xmm10
    {Form::Packssdw, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xda}},  // packssdw xmm11, xmm10
    {Form::Packsswb, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xda}},  // packsswb xmm11, xmm10
    {Form::Punpcklbw, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xda}},  // punpcklbw xmm11, xmm10
    {Form::Punpcklwd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xda}},  // punpcklwd xmm11, xmm10
    {Form::Punpckldq, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xda}},  // punpckldq xmm11, xmm10
    {Form::Pcmpgtd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xda}},  // pcmpgtd xmm11, xmm10
    {Form::Pand, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xda}},  // pand xmm11, xmm10
    {Form::Pandn, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xda}},  // pandn xmm11, xmm10
    {Form::Por, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xda}},  // por xmm11, xmm10
    {Form::Cmpps, 0, 11, 10, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xda, 0x01}},  // cmpps xmm11, xmm10, 1
    {Form::Cmppd, 0, 11, 10, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xda, 0x01}},  // cmppd xmm11, xmm10, 1
    {Form::Shufps, 0, 11, 10, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xda, 0x01}},  // shufps xmm11, xmm10, 1
    {Form::Pshufd, 0, 11, 10, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xda, 0x01}},  // pshufd xmm11, xmm10, 1
    {Form::Movmskps, 0, 10, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xd3}},  // movmskps r10d, xmm11
    {Form::Movmskpd, 0, 10, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xd3}},  // movmskpd r10d, xmm11
    {Form::MovqToXmm, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xda}},  // movq xmm11, r10
    {Form::MovqFromXmm, 0, 10, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xda}},  // movq r10, xmm11
    {Form::Cvtsi2sd, 0, 11, 10, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xda}},  // cvtsi2sd xmm11, r10
    {Form::Cvttsd2si, 0, 10, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xd3}},  // cvttsd2si r10, xmm11
    {Form::Movsd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xdb}},  // movsd xmm11, xmm11
    {Form::Movapd, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xdb}},  // movaps xmm11, xmm11
    {Form::Ucomisd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xdb}},  // ucomisd xmm11, xmm11
    {Form::Cvtsd2ss, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xdb}},  // cvtsd2ss xmm11, xmm11
    {Form::Cvtss2sd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xdb}},  // cvtss2sd xmm11, xmm11
    {Form::Xorpd, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdb}},  // xorps xmm11, xmm11
    {Form::Andpd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xdb}},  // andpd xmm11, xmm11
    {Form::Unpcklpd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xdb}},  // unpcklpd xmm11, xmm11
    {Form::Unpckhpd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xdb}},  // unpckhpd xmm11, xmm11
    {Form::Punpcklqdq, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xdb}},  // punpcklqdq xmm11, xmm11
    {Form::Movhlps, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xdb}},  // movhlps xmm11, xmm11
    {Form::Movlhps, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xdb}},  // movlhps xmm11, xmm11
    {Form::Shufpd, 0, 11, 11, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xdb, 0x01}},  // shufpd xmm11, xmm11, 1
    {Form::Pxor, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdb}},  // xorps xmm11, xmm11
    {Form::Cmpsd, 1, 11, 11, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xdb, 0x01}},  // cmpltsd xmm11, xmm11
    {Form::Roundsd, 0, 11, 11, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xdb, 0x09}},  // roundsd xmm11, xmm11, 9
    {Form::Sd, 88, 11, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xdb}},  // addsd xmm11, xmm11
    {Form::Pd, 89, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xdb}},  // mulpd xmm11, xmm11
    {Form::Ps, 89, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xdb}},  // mulps xmm11, xmm11
    {Form::Cvtps2pd, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xdb}},  // cvtps2pd xmm11, xmm11
    {Form::Unpcklps, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xdb}},  // unpcklps xmm11, xmm11
    {Form::Unpckhps, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xdb}},  // unpckhps xmm11, xmm11
    {Form::Packssdw, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xdb}},  // packssdw xmm11, xmm11
    {Form::Packsswb, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xdb}},  // packsswb xmm11, xmm11
    {Form::Punpcklbw, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xdb}},  // punpcklbw xmm11, xmm11
    {Form::Punpcklwd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xdb}},  // punpcklwd xmm11, xmm11
    {Form::Punpckldq, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xdb}},  // punpckldq xmm11, xmm11
    {Form::Pcmpgtd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xdb}},  // pcmpgtd xmm11, xmm11
    {Form::Pand, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xdb}},  // pand xmm11, xmm11
    {Form::Pandn, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xdb}},  // pandn xmm11, xmm11
    {Form::Por, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xdb}},  // por xmm11, xmm11
    {Form::Cmpps, 0, 11, 11, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xdb, 0x01}},  // cmpps xmm11, xmm11, 1
    {Form::Cmppd, 0, 11, 11, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xdb, 0x01}},  // cmppd xmm11, xmm11, 1
    {Form::Shufps, 0, 11, 11, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xdb, 0x01}},  // shufps xmm11, xmm11, 1
    {Form::Pshufd, 0, 11, 11, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xdb, 0x01}},  // pshufd xmm11, xmm11, 1
    {Form::Movmskps, 0, 11, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xdb}},  // movmskps r11d, xmm11
    {Form::Movmskpd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xdb}},  // movmskpd r11d, xmm11
    {Form::MovqToXmm, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xdb}},  // movq xmm11, r11
    {Form::MovqFromXmm, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xdb}},  // movq r11, xmm11
    {Form::Cvtsi2sd, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xdb}},  // cvtsi2sd xmm11, r11
    {Form::Cvttsd2si, 0, 11, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xdb}},  // cvttsd2si r11, xmm11
    {Form::Movsd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xdc}},  // movsd xmm11, xmm12
    {Form::Movapd, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xdc}},  // movaps xmm11, xmm12
    {Form::Ucomisd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xdc}},  // ucomisd xmm11, xmm12
    {Form::Cvtsd2ss, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xdc}},  // cvtsd2ss xmm11, xmm12
    {Form::Cvtss2sd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xdc}},  // cvtss2sd xmm11, xmm12
    {Form::Xorpd, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdc}},  // xorps xmm11, xmm12
    {Form::Andpd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xdc}},  // andpd xmm11, xmm12
    {Form::Unpcklpd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xdc}},  // unpcklpd xmm11, xmm12
    {Form::Unpckhpd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xdc}},  // unpckhpd xmm11, xmm12
    {Form::Punpcklqdq, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xdc}},  // punpcklqdq xmm11, xmm12
    {Form::Movhlps, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xdc}},  // movhlps xmm11, xmm12
    {Form::Movlhps, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xdc}},  // movlhps xmm11, xmm12
    {Form::Shufpd, 0, 11, 12, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xdc, 0x01}},  // shufpd xmm11, xmm12, 1
    {Form::Pxor, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdc}},  // xorps xmm11, xmm12
    {Form::Cmpsd, 1, 11, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xdc, 0x01}},  // cmpltsd xmm11, xmm12
    {Form::Roundsd, 0, 11, 12, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xdc, 0x09}},  // roundsd xmm11, xmm12, 9
    {Form::Sd, 88, 11, 12, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xdc}},  // addsd xmm11, xmm12
    {Form::Pd, 89, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xdc}},  // mulpd xmm11, xmm12
    {Form::Ps, 89, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xdc}},  // mulps xmm11, xmm12
    {Form::Cvtps2pd, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xdc}},  // cvtps2pd xmm11, xmm12
    {Form::Unpcklps, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xdc}},  // unpcklps xmm11, xmm12
    {Form::Unpckhps, 0, 11, 12, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xdc}},  // unpckhps xmm11, xmm12
    {Form::Packssdw, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xdc}},  // packssdw xmm11, xmm12
    {Form::Packsswb, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xdc}},  // packsswb xmm11, xmm12
    {Form::Punpcklbw, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xdc}},  // punpcklbw xmm11, xmm12
    {Form::Punpcklwd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xdc}},  // punpcklwd xmm11, xmm12
    {Form::Punpckldq, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xdc}},  // punpckldq xmm11, xmm12
    {Form::Pcmpgtd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xdc}},  // pcmpgtd xmm11, xmm12
    {Form::Pand, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xdc}},  // pand xmm11, xmm12
    {Form::Pandn, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xdc}},  // pandn xmm11, xmm12
    {Form::Por, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xdc}},  // por xmm11, xmm12
    {Form::Cmpps, 0, 11, 12, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xdc, 0x01}},  // cmpps xmm11, xmm12, 1
    {Form::Cmppd, 0, 11, 12, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xdc, 0x01}},  // cmppd xmm11, xmm12, 1
    {Form::Shufps, 0, 11, 12, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xdc, 0x01}},  // shufps xmm11, xmm12, 1
    {Form::Pshufd, 0, 11, 12, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xdc, 0x01}},  // pshufd xmm11, xmm12, 1
    {Form::Movmskps, 0, 12, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xe3}},  // movmskps r12d, xmm11
    {Form::Movmskpd, 0, 12, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xe3}},  // movmskpd r12d, xmm11
    {Form::MovqToXmm, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xdc}},  // movq xmm11, r12
    {Form::MovqFromXmm, 0, 12, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xdc}},  // movq r12, xmm11
    {Form::Cvtsi2sd, 0, 11, 12, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xdc}},  // cvtsi2sd xmm11, r12
    {Form::Cvttsd2si, 0, 12, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xe3}},  // cvttsd2si r12, xmm11
    {Form::Movsd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xdd}},  // movsd xmm11, xmm13
    {Form::Movapd, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xdd}},  // movaps xmm11, xmm13
    {Form::Ucomisd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xdd}},  // ucomisd xmm11, xmm13
    {Form::Cvtsd2ss, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xdd}},  // cvtsd2ss xmm11, xmm13
    {Form::Cvtss2sd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xdd}},  // cvtss2sd xmm11, xmm13
    {Form::Xorpd, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdd}},  // xorps xmm11, xmm13
    {Form::Andpd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xdd}},  // andpd xmm11, xmm13
    {Form::Unpcklpd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xdd}},  // unpcklpd xmm11, xmm13
    {Form::Unpckhpd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xdd}},  // unpckhpd xmm11, xmm13
    {Form::Punpcklqdq, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xdd}},  // punpcklqdq xmm11, xmm13
    {Form::Movhlps, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xdd}},  // movhlps xmm11, xmm13
    {Form::Movlhps, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xdd}},  // movlhps xmm11, xmm13
    {Form::Shufpd, 0, 11, 13, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xdd, 0x01}},  // shufpd xmm11, xmm13, 1
    {Form::Pxor, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdd}},  // xorps xmm11, xmm13
    {Form::Cmpsd, 1, 11, 13, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xdd, 0x01}},  // cmpltsd xmm11, xmm13
    {Form::Roundsd, 0, 11, 13, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xdd, 0x09}},  // roundsd xmm11, xmm13, 9
    {Form::Sd, 88, 11, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xdd}},  // addsd xmm11, xmm13
    {Form::Pd, 89, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xdd}},  // mulpd xmm11, xmm13
    {Form::Ps, 89, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xdd}},  // mulps xmm11, xmm13
    {Form::Cvtps2pd, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xdd}},  // cvtps2pd xmm11, xmm13
    {Form::Unpcklps, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xdd}},  // unpcklps xmm11, xmm13
    {Form::Unpckhps, 0, 11, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xdd}},  // unpckhps xmm11, xmm13
    {Form::Packssdw, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xdd}},  // packssdw xmm11, xmm13
    {Form::Packsswb, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xdd}},  // packsswb xmm11, xmm13
    {Form::Punpcklbw, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xdd}},  // punpcklbw xmm11, xmm13
    {Form::Punpcklwd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xdd}},  // punpcklwd xmm11, xmm13
    {Form::Punpckldq, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xdd}},  // punpckldq xmm11, xmm13
    {Form::Pcmpgtd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xdd}},  // pcmpgtd xmm11, xmm13
    {Form::Pand, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xdd}},  // pand xmm11, xmm13
    {Form::Pandn, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xdd}},  // pandn xmm11, xmm13
    {Form::Por, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xdd}},  // por xmm11, xmm13
    {Form::Cmpps, 0, 11, 13, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xdd, 0x01}},  // cmpps xmm11, xmm13, 1
    {Form::Cmppd, 0, 11, 13, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xdd, 0x01}},  // cmppd xmm11, xmm13, 1
    {Form::Shufps, 0, 11, 13, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xdd, 0x01}},  // shufps xmm11, xmm13, 1
    {Form::Pshufd, 0, 11, 13, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xdd, 0x01}},  // pshufd xmm11, xmm13, 1
    {Form::Movmskps, 0, 13, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xeb}},  // movmskps r13d, xmm11
    {Form::Movmskpd, 0, 13, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xeb}},  // movmskpd r13d, xmm11
    {Form::MovqToXmm, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xdd}},  // movq xmm11, r13
    {Form::MovqFromXmm, 0, 13, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xdd}},  // movq r13, xmm11
    {Form::Cvtsi2sd, 0, 11, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xdd}},  // cvtsi2sd xmm11, r13
    {Form::Cvttsd2si, 0, 13, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xeb}},  // cvttsd2si r13, xmm11
    {Form::Movsd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xde}},  // movsd xmm11, xmm14
    {Form::Movapd, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xde}},  // movaps xmm11, xmm14
    {Form::Ucomisd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xde}},  // ucomisd xmm11, xmm14
    {Form::Cvtsd2ss, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xde}},  // cvtsd2ss xmm11, xmm14
    {Form::Cvtss2sd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xde}},  // cvtss2sd xmm11, xmm14
    {Form::Xorpd, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xde}},  // xorps xmm11, xmm14
    {Form::Andpd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xde}},  // andpd xmm11, xmm14
    {Form::Unpcklpd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xde}},  // unpcklpd xmm11, xmm14
    {Form::Unpckhpd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xde}},  // unpckhpd xmm11, xmm14
    {Form::Punpcklqdq, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xde}},  // punpcklqdq xmm11, xmm14
    {Form::Movhlps, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xde}},  // movhlps xmm11, xmm14
    {Form::Movlhps, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xde}},  // movlhps xmm11, xmm14
    {Form::Shufpd, 0, 11, 14, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xde, 0x01}},  // shufpd xmm11, xmm14, 1
    {Form::Pxor, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xde}},  // xorps xmm11, xmm14
    {Form::Cmpsd, 1, 11, 14, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xde, 0x01}},  // cmpltsd xmm11, xmm14
    {Form::Roundsd, 0, 11, 14, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xde, 0x09}},  // roundsd xmm11, xmm14, 9
    {Form::Sd, 88, 11, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xde}},  // addsd xmm11, xmm14
    {Form::Pd, 89, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xde}},  // mulpd xmm11, xmm14
    {Form::Ps, 89, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xde}},  // mulps xmm11, xmm14
    {Form::Cvtps2pd, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xde}},  // cvtps2pd xmm11, xmm14
    {Form::Unpcklps, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xde}},  // unpcklps xmm11, xmm14
    {Form::Unpckhps, 0, 11, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xde}},  // unpckhps xmm11, xmm14
    {Form::Packssdw, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xde}},  // packssdw xmm11, xmm14
    {Form::Packsswb, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xde}},  // packsswb xmm11, xmm14
    {Form::Punpcklbw, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xde}},  // punpcklbw xmm11, xmm14
    {Form::Punpcklwd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xde}},  // punpcklwd xmm11, xmm14
    {Form::Punpckldq, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xde}},  // punpckldq xmm11, xmm14
    {Form::Pcmpgtd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xde}},  // pcmpgtd xmm11, xmm14
    {Form::Pand, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xde}},  // pand xmm11, xmm14
    {Form::Pandn, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xde}},  // pandn xmm11, xmm14
    {Form::Por, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xde}},  // por xmm11, xmm14
    {Form::Cmpps, 0, 11, 14, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xde, 0x01}},  // cmpps xmm11, xmm14, 1
    {Form::Cmppd, 0, 11, 14, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xde, 0x01}},  // cmppd xmm11, xmm14, 1
    {Form::Shufps, 0, 11, 14, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xde, 0x01}},  // shufps xmm11, xmm14, 1
    {Form::Pshufd, 0, 11, 14, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xde, 0x01}},  // pshufd xmm11, xmm14, 1
    {Form::Movmskps, 0, 14, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xf3}},  // movmskps r14d, xmm11
    {Form::Movmskpd, 0, 14, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xf3}},  // movmskpd r14d, xmm11
    {Form::MovqToXmm, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xde}},  // movq xmm11, r14
    {Form::MovqFromXmm, 0, 14, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xde}},  // movq r14, xmm11
    {Form::Cvtsi2sd, 0, 11, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xde}},  // cvtsi2sd xmm11, r14
    {Form::Cvttsd2si, 0, 14, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xf3}},  // cvttsd2si r14, xmm11
    {Form::Movsd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x10, 0xdf}},  // movsd xmm11, xmm15
    {Form::Movapd, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x28, 0xdf}},  // movaps xmm11, xmm15
    {Form::Ucomisd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x2e, 0xdf}},  // ucomisd xmm11, xmm15
    {Form::Cvtsd2ss, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5a, 0xdf}},  // cvtsd2ss xmm11, xmm15
    {Form::Cvtss2sd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0xf3, 0x45, 0x0f, 0x5a, 0xdf}},  // cvtss2sd xmm11, xmm15
    {Form::Xorpd, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdf}},  // xorps xmm11, xmm15
    {Form::Andpd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x54, 0xdf}},  // andpd xmm11, xmm15
    {Form::Unpcklpd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x14, 0xdf}},  // unpcklpd xmm11, xmm15
    {Form::Unpckhpd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x15, 0xdf}},  // unpckhpd xmm11, xmm15
    {Form::Punpcklqdq, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6c, 0xdf}},  // punpcklqdq xmm11, xmm15
    {Form::Movhlps, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x12, 0xdf}},  // movhlps xmm11, xmm15
    {Form::Movlhps, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x16, 0xdf}},  // movlhps xmm11, xmm15
    {Form::Shufpd, 0, 11, 15, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc6, 0xdf, 0x01}},  // shufpd xmm11, xmm15, 1
    {Form::Pxor, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x57, 0xdf}},  // xorps xmm11, xmm15
    {Form::Cmpsd, 1, 11, 15, 255, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0xc2, 0xdf, 0x01}},  // cmpltsd xmm11, xmm15
    {Form::Roundsd, 0, 11, 15, 255, 255, 1, 0, 9, 7, {0x66, 0x45, 0x0f, 0x3a, 0x0b, 0xdf, 0x09}},  // roundsd xmm11, xmm15, 9
    {Form::Sd, 88, 11, 15, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xdf}},  // addsd xmm11, xmm15
    {Form::Pd, 89, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xdf}},  // mulpd xmm11, xmm15
    {Form::Ps, 89, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xdf}},  // mulps xmm11, xmm15
    {Form::Cvtps2pd, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5a, 0xdf}},  // cvtps2pd xmm11, xmm15
    {Form::Unpcklps, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x14, 0xdf}},  // unpcklps xmm11, xmm15
    {Form::Unpckhps, 0, 11, 15, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x15, 0xdf}},  // unpckhps xmm11, xmm15
    {Form::Packssdw, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x6b, 0xdf}},  // packssdw xmm11, xmm15
    {Form::Packsswb, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x63, 0xdf}},  // packsswb xmm11, xmm15
    {Form::Punpcklbw, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x60, 0xdf}},  // punpcklbw xmm11, xmm15
    {Form::Punpcklwd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x61, 0xdf}},  // punpcklwd xmm11, xmm15
    {Form::Punpckldq, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x62, 0xdf}},  // punpckldq xmm11, xmm15
    {Form::Pcmpgtd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x66, 0xdf}},  // pcmpgtd xmm11, xmm15
    {Form::Pand, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdb, 0xdf}},  // pand xmm11, xmm15
    {Form::Pandn, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xdf, 0xdf}},  // pandn xmm11, xmm15
    {Form::Por, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0xeb, 0xdf}},  // por xmm11, xmm15
    {Form::Cmpps, 0, 11, 15, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc2, 0xdf, 0x01}},  // cmpps xmm11, xmm15, 1
    {Form::Cmppd, 0, 11, 15, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0xc2, 0xdf, 0x01}},  // cmppd xmm11, xmm15, 1
    {Form::Shufps, 0, 11, 15, 255, 255, 1, 0, 1, 5, {0x45, 0x0f, 0xc6, 0xdf, 0x01}},  // shufps xmm11, xmm15, 1
    {Form::Pshufd, 0, 11, 15, 255, 255, 1, 0, 1, 6, {0x66, 0x45, 0x0f, 0x70, 0xdf, 0x01}},  // pshufd xmm11, xmm15, 1
    {Form::Movmskps, 0, 15, 11, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x50, 0xfb}},  // movmskps r15d, xmm11
    {Form::Movmskpd, 0, 15, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x50, 0xfb}},  // movmskpd r15d, xmm11
    {Form::MovqToXmm, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x6e, 0xdf}},  // movq xmm11, r15
    {Form::MovqFromXmm, 0, 15, 11, 255, 255, 1, 0, 0, 5, {0x66, 0x4d, 0x0f, 0x7e, 0xdf}},  // movq r15, xmm11
    {Form::Cvtsi2sd, 0, 11, 15, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2a, 0xdf}},  // cvtsi2sd xmm11, r15
    {Form::Cvttsd2si, 0, 15, 11, 255, 255, 1, 0, 0, 5, {0xf2, 0x4d, 0x0f, 0x2c, 0xfb}},  // cvttsd2si r15, xmm11
    {Form::Sd, 81, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x51, 0xc3}},  // sqrtsd xmm0, xmm3
    {Form::Pd, 81, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x51, 0xc3}},  // sqrtpd xmm0, xmm3
    {Form::Ps, 81, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x51, 0xc3}},  // sqrtps xmm0, xmm3
    {Form::Sd, 81, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x51, 0xce}},  // sqrtsd xmm9, xmm14
    {Form::Pd, 81, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x51, 0xce}},  // sqrtpd xmm9, xmm14
    {Form::Ps, 81, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x51, 0xce}},  // sqrtps xmm9, xmm14
    {Form::Sd, 81, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x51, 0xe5}},  // sqrtsd xmm4, xmm5
    {Form::Pd, 81, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x51, 0xe5}},  // sqrtpd xmm4, xmm5
    {Form::Ps, 81, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x51, 0xe5}},  // sqrtps xmm4, xmm5
    {Form::Sd, 81, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x51, 0xe5}},  // sqrtsd xmm12, xmm13
    {Form::Pd, 81, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x51, 0xe5}},  // sqrtpd xmm12, xmm13
    {Form::Ps, 81, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x51, 0xe5}},  // sqrtps xmm12, xmm13
    {Form::Sd, 81, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x51, 0xf8}},  // sqrtsd xmm7, xmm8
    {Form::Pd, 81, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x51, 0xf8}},  // sqrtpd xmm7, xmm8
    {Form::Ps, 81, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x51, 0xf8}},  // sqrtps xmm7, xmm8
    {Form::SdLoad, 81, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x43, 0x08}},  // sqrtsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x4b, 0x08}},  // sqrtsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x53, 0x08}},  // sqrtsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x5b, 0x08}},  // sqrtsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x63, 0x08}},  // sqrtsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x6b, 0x08}},  // sqrtsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x73, 0x08}},  // sqrtsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x51, 0x7b, 0x08}},  // sqrtsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x43, 0x08}},  // sqrtsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x4b, 0x08}},  // sqrtsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x53, 0x08}},  // sqrtsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x5b, 0x08}},  // sqrtsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x63, 0x08}},  // sqrtsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x6b, 0x08}},  // sqrtsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x73, 0x08}},  // sqrtsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x51, 0x7b, 0x08}},  // sqrtsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 81, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x51, 0x10}},  // sqrtsd xmm2, qword ptr [rax]
    {Form::SdLoad, 81, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x51, 0x54, 0x24, 0x08}},  // sqrtsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 81, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x51, 0x55, 0x00}},  // sqrtsd xmm2, qword ptr [r13]
    {Form::SdLoad, 81, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x51, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sqrtsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 81, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x51, 0x95, 0x45, 0x23, 0x01, 0x00}},  // sqrtsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 81, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x51, 0x08}},  // sqrtsd xmm9, qword ptr [rax]
    {Form::SdLoad, 81, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x51, 0x4c, 0x24, 0x08}},  // sqrtsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 81, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x51, 0x4d, 0x00}},  // sqrtsd xmm9, qword ptr [r13]
    {Form::SdLoad, 81, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x51, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // sqrtsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 81, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x51, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // sqrtsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 88, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xc3}},  // addsd xmm0, xmm3
    {Form::Pd, 88, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x58, 0xc3}},  // addpd xmm0, xmm3
    {Form::Ps, 88, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x58, 0xc3}},  // addps xmm0, xmm3
    {Form::Sd, 88, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xce}},  // addsd xmm9, xmm14
    {Form::Pd, 88, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x58, 0xce}},  // addpd xmm9, xmm14
    {Form::Ps, 88, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x58, 0xce}},  // addps xmm9, xmm14
    {Form::Sd, 88, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0xe5}},  // addsd xmm4, xmm5
    {Form::Pd, 88, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x58, 0xe5}},  // addpd xmm4, xmm5
    {Form::Ps, 88, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x58, 0xe5}},  // addps xmm4, xmm5
    {Form::Sd, 88, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x58, 0xe5}},  // addsd xmm12, xmm13
    {Form::Pd, 88, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x58, 0xe5}},  // addpd xmm12, xmm13
    {Form::Ps, 88, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x58, 0xe5}},  // addps xmm12, xmm13
    {Form::Sd, 88, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x58, 0xf8}},  // addsd xmm7, xmm8
    {Form::Pd, 88, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x58, 0xf8}},  // addpd xmm7, xmm8
    {Form::Ps, 88, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x58, 0xf8}},  // addps xmm7, xmm8
    {Form::SdLoad, 88, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x43, 0x08}},  // addsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x4b, 0x08}},  // addsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x53, 0x08}},  // addsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x5b, 0x08}},  // addsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x63, 0x08}},  // addsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x6b, 0x08}},  // addsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x73, 0x08}},  // addsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x58, 0x7b, 0x08}},  // addsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x43, 0x08}},  // addsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x4b, 0x08}},  // addsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x53, 0x08}},  // addsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x5b, 0x08}},  // addsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x63, 0x08}},  // addsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x6b, 0x08}},  // addsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x73, 0x08}},  // addsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x58, 0x7b, 0x08}},  // addsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 88, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x58, 0x10}},  // addsd xmm2, qword ptr [rax]
    {Form::SdLoad, 88, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x58, 0x54, 0x24, 0x08}},  // addsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 88, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x58, 0x55, 0x00}},  // addsd xmm2, qword ptr [r13]
    {Form::SdLoad, 88, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x58, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // addsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 88, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x58, 0x95, 0x45, 0x23, 0x01, 0x00}},  // addsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 88, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x58, 0x08}},  // addsd xmm9, qword ptr [rax]
    {Form::SdLoad, 88, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x58, 0x4c, 0x24, 0x08}},  // addsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 88, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x58, 0x4d, 0x00}},  // addsd xmm9, qword ptr [r13]
    {Form::SdLoad, 88, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x58, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // addsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 88, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x58, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // addsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 89, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x59, 0xc3}},  // mulsd xmm0, xmm3
    {Form::Pd, 89, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xc3}},  // mulpd xmm0, xmm3
    {Form::Ps, 89, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xc3}},  // mulps xmm0, xmm3
    {Form::Sd, 89, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x59, 0xce}},  // mulsd xmm9, xmm14
    {Form::Pd, 89, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xce}},  // mulpd xmm9, xmm14
    {Form::Ps, 89, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xce}},  // mulps xmm9, xmm14
    {Form::Sd, 89, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x59, 0xe5}},  // mulsd xmm4, xmm5
    {Form::Pd, 89, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x59, 0xe5}},  // mulpd xmm4, xmm5
    {Form::Ps, 89, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x59, 0xe5}},  // mulps xmm4, xmm5
    {Form::Sd, 89, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x59, 0xe5}},  // mulsd xmm12, xmm13
    {Form::Pd, 89, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x59, 0xe5}},  // mulpd xmm12, xmm13
    {Form::Ps, 89, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x59, 0xe5}},  // mulps xmm12, xmm13
    {Form::Sd, 89, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x59, 0xf8}},  // mulsd xmm7, xmm8
    {Form::Pd, 89, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x59, 0xf8}},  // mulpd xmm7, xmm8
    {Form::Ps, 89, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x59, 0xf8}},  // mulps xmm7, xmm8
    {Form::SdLoad, 89, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x43, 0x08}},  // mulsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x4b, 0x08}},  // mulsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x53, 0x08}},  // mulsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x5b, 0x08}},  // mulsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x63, 0x08}},  // mulsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x6b, 0x08}},  // mulsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x73, 0x08}},  // mulsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x59, 0x7b, 0x08}},  // mulsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x43, 0x08}},  // mulsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x4b, 0x08}},  // mulsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x53, 0x08}},  // mulsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x5b, 0x08}},  // mulsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x63, 0x08}},  // mulsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x6b, 0x08}},  // mulsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x73, 0x08}},  // mulsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x59, 0x7b, 0x08}},  // mulsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 89, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x59, 0x10}},  // mulsd xmm2, qword ptr [rax]
    {Form::SdLoad, 89, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x59, 0x54, 0x24, 0x08}},  // mulsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 89, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x59, 0x55, 0x00}},  // mulsd xmm2, qword ptr [r13]
    {Form::SdLoad, 89, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x59, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mulsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 89, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x59, 0x95, 0x45, 0x23, 0x01, 0x00}},  // mulsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 89, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x59, 0x08}},  // mulsd xmm9, qword ptr [rax]
    {Form::SdLoad, 89, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x59, 0x4c, 0x24, 0x08}},  // mulsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 89, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x59, 0x4d, 0x00}},  // mulsd xmm9, qword ptr [r13]
    {Form::SdLoad, 89, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x59, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // mulsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 89, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x59, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // mulsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 92, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5c, 0xc3}},  // subsd xmm0, xmm3
    {Form::Pd, 92, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5c, 0xc3}},  // subpd xmm0, xmm3
    {Form::Ps, 92, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x5c, 0xc3}},  // subps xmm0, xmm3
    {Form::Sd, 92, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5c, 0xce}},  // subsd xmm9, xmm14
    {Form::Pd, 92, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5c, 0xce}},  // subpd xmm9, xmm14
    {Form::Ps, 92, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5c, 0xce}},  // subps xmm9, xmm14
    {Form::Sd, 92, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5c, 0xe5}},  // subsd xmm4, xmm5
    {Form::Pd, 92, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5c, 0xe5}},  // subpd xmm4, xmm5
    {Form::Ps, 92, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x5c, 0xe5}},  // subps xmm4, xmm5
    {Form::Sd, 92, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5c, 0xe5}},  // subsd xmm12, xmm13
    {Form::Pd, 92, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5c, 0xe5}},  // subpd xmm12, xmm13
    {Form::Ps, 92, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5c, 0xe5}},  // subps xmm12, xmm13
    {Form::Sd, 92, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x5c, 0xf8}},  // subsd xmm7, xmm8
    {Form::Pd, 92, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x5c, 0xf8}},  // subpd xmm7, xmm8
    {Form::Ps, 92, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x5c, 0xf8}},  // subps xmm7, xmm8
    {Form::SdLoad, 92, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x43, 0x08}},  // subsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x4b, 0x08}},  // subsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x53, 0x08}},  // subsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x5b, 0x08}},  // subsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x63, 0x08}},  // subsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x6b, 0x08}},  // subsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x73, 0x08}},  // subsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5c, 0x7b, 0x08}},  // subsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x43, 0x08}},  // subsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x4b, 0x08}},  // subsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x53, 0x08}},  // subsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x5b, 0x08}},  // subsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x63, 0x08}},  // subsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x6b, 0x08}},  // subsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x73, 0x08}},  // subsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5c, 0x7b, 0x08}},  // subsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 92, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5c, 0x10}},  // subsd xmm2, qword ptr [rax]
    {Form::SdLoad, 92, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x5c, 0x54, 0x24, 0x08}},  // subsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 92, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x5c, 0x55, 0x00}},  // subsd xmm2, qword ptr [r13]
    {Form::SdLoad, 92, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x5c, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // subsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 92, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x5c, 0x95, 0x45, 0x23, 0x01, 0x00}},  // subsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 92, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5c, 0x08}},  // subsd xmm9, qword ptr [rax]
    {Form::SdLoad, 92, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x5c, 0x4c, 0x24, 0x08}},  // subsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 92, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x5c, 0x4d, 0x00}},  // subsd xmm9, qword ptr [r13]
    {Form::SdLoad, 92, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x5c, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // subsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 92, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x5c, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // subsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 93, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5d, 0xc3}},  // minsd xmm0, xmm3
    {Form::Pd, 93, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5d, 0xc3}},  // minpd xmm0, xmm3
    {Form::Ps, 93, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x5d, 0xc3}},  // minps xmm0, xmm3
    {Form::Sd, 93, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5d, 0xce}},  // minsd xmm9, xmm14
    {Form::Pd, 93, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5d, 0xce}},  // minpd xmm9, xmm14
    {Form::Ps, 93, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5d, 0xce}},  // minps xmm9, xmm14
    {Form::Sd, 93, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5d, 0xe5}},  // minsd xmm4, xmm5
    {Form::Pd, 93, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5d, 0xe5}},  // minpd xmm4, xmm5
    {Form::Ps, 93, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x5d, 0xe5}},  // minps xmm4, xmm5
    {Form::Sd, 93, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5d, 0xe5}},  // minsd xmm12, xmm13
    {Form::Pd, 93, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5d, 0xe5}},  // minpd xmm12, xmm13
    {Form::Ps, 93, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5d, 0xe5}},  // minps xmm12, xmm13
    {Form::Sd, 93, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x5d, 0xf8}},  // minsd xmm7, xmm8
    {Form::Pd, 93, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x5d, 0xf8}},  // minpd xmm7, xmm8
    {Form::Ps, 93, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x5d, 0xf8}},  // minps xmm7, xmm8
    {Form::SdLoad, 93, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x43, 0x08}},  // minsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x4b, 0x08}},  // minsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x53, 0x08}},  // minsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x5b, 0x08}},  // minsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x63, 0x08}},  // minsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x6b, 0x08}},  // minsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x73, 0x08}},  // minsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5d, 0x7b, 0x08}},  // minsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x43, 0x08}},  // minsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x4b, 0x08}},  // minsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x53, 0x08}},  // minsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x5b, 0x08}},  // minsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x63, 0x08}},  // minsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x6b, 0x08}},  // minsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x73, 0x08}},  // minsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5d, 0x7b, 0x08}},  // minsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 93, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5d, 0x10}},  // minsd xmm2, qword ptr [rax]
    {Form::SdLoad, 93, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x5d, 0x54, 0x24, 0x08}},  // minsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 93, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x5d, 0x55, 0x00}},  // minsd xmm2, qword ptr [r13]
    {Form::SdLoad, 93, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x5d, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // minsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 93, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x5d, 0x95, 0x45, 0x23, 0x01, 0x00}},  // minsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 93, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5d, 0x08}},  // minsd xmm9, qword ptr [rax]
    {Form::SdLoad, 93, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x5d, 0x4c, 0x24, 0x08}},  // minsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 93, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x5d, 0x4d, 0x00}},  // minsd xmm9, qword ptr [r13]
    {Form::SdLoad, 93, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x5d, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // minsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 93, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x5d, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // minsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 94, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5e, 0xc3}},  // divsd xmm0, xmm3
    {Form::Pd, 94, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5e, 0xc3}},  // divpd xmm0, xmm3
    {Form::Ps, 94, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x5e, 0xc3}},  // divps xmm0, xmm3
    {Form::Sd, 94, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5e, 0xce}},  // divsd xmm9, xmm14
    {Form::Pd, 94, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5e, 0xce}},  // divpd xmm9, xmm14
    {Form::Ps, 94, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5e, 0xce}},  // divps xmm9, xmm14
    {Form::Sd, 94, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5e, 0xe5}},  // divsd xmm4, xmm5
    {Form::Pd, 94, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5e, 0xe5}},  // divpd xmm4, xmm5
    {Form::Ps, 94, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x5e, 0xe5}},  // divps xmm4, xmm5
    {Form::Sd, 94, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5e, 0xe5}},  // divsd xmm12, xmm13
    {Form::Pd, 94, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5e, 0xe5}},  // divpd xmm12, xmm13
    {Form::Ps, 94, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5e, 0xe5}},  // divps xmm12, xmm13
    {Form::Sd, 94, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x5e, 0xf8}},  // divsd xmm7, xmm8
    {Form::Pd, 94, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x5e, 0xf8}},  // divpd xmm7, xmm8
    {Form::Ps, 94, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x5e, 0xf8}},  // divps xmm7, xmm8
    {Form::SdLoad, 94, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x43, 0x08}},  // divsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x4b, 0x08}},  // divsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x53, 0x08}},  // divsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x5b, 0x08}},  // divsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x63, 0x08}},  // divsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x6b, 0x08}},  // divsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x73, 0x08}},  // divsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5e, 0x7b, 0x08}},  // divsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x43, 0x08}},  // divsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x4b, 0x08}},  // divsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x53, 0x08}},  // divsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x5b, 0x08}},  // divsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x63, 0x08}},  // divsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x6b, 0x08}},  // divsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x73, 0x08}},  // divsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5e, 0x7b, 0x08}},  // divsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 94, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5e, 0x10}},  // divsd xmm2, qword ptr [rax]
    {Form::SdLoad, 94, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x5e, 0x54, 0x24, 0x08}},  // divsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 94, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x5e, 0x55, 0x00}},  // divsd xmm2, qword ptr [r13]
    {Form::SdLoad, 94, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x5e, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // divsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 94, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x5e, 0x95, 0x45, 0x23, 0x01, 0x00}},  // divsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 94, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5e, 0x08}},  // divsd xmm9, qword ptr [rax]
    {Form::SdLoad, 94, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x5e, 0x4c, 0x24, 0x08}},  // divsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 94, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x5e, 0x4d, 0x00}},  // divsd xmm9, qword ptr [r13]
    {Form::SdLoad, 94, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x5e, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // divsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 94, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x5e, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // divsd xmm9, qword ptr [rbp + 74565]
    {Form::Sd, 95, 0, 3, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5f, 0xc3}},  // maxsd xmm0, xmm3
    {Form::Pd, 95, 0, 3, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5f, 0xc3}},  // maxpd xmm0, xmm3
    {Form::Ps, 95, 0, 3, 255, 255, 1, 0, 0, 3, {0x0f, 0x5f, 0xc3}},  // maxps xmm0, xmm3
    {Form::Sd, 95, 9, 14, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5f, 0xce}},  // maxsd xmm9, xmm14
    {Form::Pd, 95, 9, 14, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5f, 0xce}},  // maxpd xmm9, xmm14
    {Form::Ps, 95, 9, 14, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5f, 0xce}},  // maxps xmm9, xmm14
    {Form::Sd, 95, 4, 5, 255, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5f, 0xe5}},  // maxsd xmm4, xmm5
    {Form::Pd, 95, 4, 5, 255, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x5f, 0xe5}},  // maxpd xmm4, xmm5
    {Form::Ps, 95, 4, 5, 255, 255, 1, 0, 0, 3, {0x0f, 0x5f, 0xe5}},  // maxps xmm4, xmm5
    {Form::Sd, 95, 12, 13, 255, 255, 1, 0, 0, 5, {0xf2, 0x45, 0x0f, 0x5f, 0xe5}},  // maxsd xmm12, xmm13
    {Form::Pd, 95, 12, 13, 255, 255, 1, 0, 0, 5, {0x66, 0x45, 0x0f, 0x5f, 0xe5}},  // maxpd xmm12, xmm13
    {Form::Ps, 95, 12, 13, 255, 255, 1, 0, 0, 4, {0x45, 0x0f, 0x5f, 0xe5}},  // maxps xmm12, xmm13
    {Form::Sd, 95, 7, 8, 255, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x5f, 0xf8}},  // maxsd xmm7, xmm8
    {Form::Pd, 95, 7, 8, 255, 255, 1, 0, 0, 5, {0x66, 0x41, 0x0f, 0x5f, 0xf8}},  // maxpd xmm7, xmm8
    {Form::Ps, 95, 7, 8, 255, 255, 1, 0, 0, 4, {0x41, 0x0f, 0x5f, 0xf8}},  // maxps xmm7, xmm8
    {Form::SdLoad, 95, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x43, 0x08}},  // maxsd xmm0, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x4b, 0x08}},  // maxsd xmm1, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x53, 0x08}},  // maxsd xmm2, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x5b, 0x08}},  // maxsd xmm3, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x63, 0x08}},  // maxsd xmm4, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x6b, 0x08}},  // maxsd xmm5, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x73, 0x08}},  // maxsd xmm6, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x5f, 0x7b, 0x08}},  // maxsd xmm7, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x43, 0x08}},  // maxsd xmm8, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x4b, 0x08}},  // maxsd xmm9, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x53, 0x08}},  // maxsd xmm10, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x5b, 0x08}},  // maxsd xmm11, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x63, 0x08}},  // maxsd xmm12, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x6b, 0x08}},  // maxsd xmm13, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x73, 0x08}},  // maxsd xmm14, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x5f, 0x7b, 0x08}},  // maxsd xmm15, qword ptr [rbx + 8]
    {Form::SdLoad, 95, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x5f, 0x10}},  // maxsd xmm2, qword ptr [rax]
    {Form::SdLoad, 95, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x5f, 0x54, 0x24, 0x08}},  // maxsd xmm2, qword ptr [rsp + 8]
    {Form::SdLoad, 95, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x5f, 0x55, 0x00}},  // maxsd xmm2, qword ptr [r13]
    {Form::SdLoad, 95, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x5f, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // maxsd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 95, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x5f, 0x95, 0x45, 0x23, 0x01, 0x00}},  // maxsd xmm2, qword ptr [rbp + 74565]
    {Form::SdLoad, 95, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x5f, 0x08}},  // maxsd xmm9, qword ptr [rax]
    {Form::SdLoad, 95, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x5f, 0x4c, 0x24, 0x08}},  // maxsd xmm9, qword ptr [rsp + 8]
    {Form::SdLoad, 95, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x5f, 0x4d, 0x00}},  // maxsd xmm9, qword ptr [r13]
    {Form::SdLoad, 95, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x5f, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // maxsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::SdLoad, 95, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x5f, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // maxsd xmm9, qword ptr [rbp + 74565]
    {Form::Cmpsd, 0, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x00}},  // cmpsd xmm3, xmm12, 0
    {Form::Cmpsd, 1, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x01}},  // cmpsd xmm3, xmm12, 1
    {Form::Cmpsd, 2, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x02}},  // cmpsd xmm3, xmm12, 2
    {Form::Cmpsd, 3, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x03}},  // cmpsd xmm3, xmm12, 3
    {Form::Cmpsd, 4, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x04}},  // cmpsd xmm3, xmm12, 4
    {Form::Cmpsd, 5, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x05}},  // cmpsd xmm3, xmm12, 5
    {Form::Cmpsd, 6, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x06}},  // cmpsd xmm3, xmm12, 6
    {Form::Cmpsd, 7, 3, 12, 255, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0xc2, 0xdc, 0x07}},  // cmpsd xmm3, xmm12, 7
    {Form::Loadsd, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x43, 0x08}},  // movsd xmm0, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x4b, 0x08}},  // movsd xmm1, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x53, 0x08}},  // movsd xmm2, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x5b, 0x08}},  // movsd xmm3, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x63, 0x08}},  // movsd xmm4, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x6b, 0x08}},  // movsd xmm5, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x73, 0x08}},  // movsd xmm6, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x7b, 0x08}},  // movsd xmm7, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x43, 0x08}},  // movsd xmm8, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x4b, 0x08}},  // movsd xmm9, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x53, 0x08}},  // movsd xmm10, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x5b, 0x08}},  // movsd xmm11, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x63, 0x08}},  // movsd xmm12, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x6b, 0x08}},  // movsd xmm13, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x73, 0x08}},  // movsd xmm14, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x10, 0x7b, 0x08}},  // movsd xmm15, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x10}},  // movsd xmm2, qword ptr [rax]
    {Form::Loadsd, 0, 2, 0, 0, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x50, 0x08}},  // movsd xmm2, qword ptr [rax + 8]
    {Form::Loadsd, 0, 2, 0, 0, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x50, 0x80}},  // movsd xmm2, qword ptr [rax - 128]
    {Form::Loadsd, 0, 2, 0, 0, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x90, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rax + 74565]
    {Form::Loadsd, 0, 2, 0, 1, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x11}},  // movsd xmm2, qword ptr [rcx]
    {Form::Loadsd, 0, 2, 0, 1, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x51, 0x08}},  // movsd xmm2, qword ptr [rcx + 8]
    {Form::Loadsd, 0, 2, 0, 1, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x51, 0x80}},  // movsd xmm2, qword ptr [rcx - 128]
    {Form::Loadsd, 0, 2, 0, 1, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x91, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rcx + 74565]
    {Form::Loadsd, 0, 2, 0, 2, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x12}},  // movsd xmm2, qword ptr [rdx]
    {Form::Loadsd, 0, 2, 0, 2, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x52, 0x08}},  // movsd xmm2, qword ptr [rdx + 8]
    {Form::Loadsd, 0, 2, 0, 2, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x52, 0x80}},  // movsd xmm2, qword ptr [rdx - 128]
    {Form::Loadsd, 0, 2, 0, 2, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x92, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rdx + 74565]
    {Form::Loadsd, 0, 2, 0, 3, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x13}},  // movsd xmm2, qword ptr [rbx]
    {Form::Loadsd, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x53, 0x08}},  // movsd xmm2, qword ptr [rbx + 8]
    {Form::Loadsd, 0, 2, 0, 3, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x53, 0x80}},  // movsd xmm2, qword ptr [rbx - 128]
    {Form::Loadsd, 0, 2, 0, 3, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x93, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rbx + 74565]
    {Form::Loadsd, 0, 2, 0, 4, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0x10, 0x14, 0x24}},  // movsd xmm2, qword ptr [rsp]
    {Form::Loadsd, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0x24, 0x08}},  // movsd xmm2, qword ptr [rsp + 8]
    {Form::Loadsd, 0, 2, 0, 4, 255, 1, -128, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0x24, 0x80}},  // movsd xmm2, qword ptr [rsp - 128]
    {Form::Loadsd, 0, 2, 0, 4, 255, 1, 74565, 0, 9, {0xf2, 0x0f, 0x10, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rsp + 74565]
    {Form::Loadsd, 0, 2, 0, 5, 255, 1, 0, 0, 5, {0xf2, 0x0f, 0x10, 0x55, 0x00}},  // movsd xmm2, qword ptr [rbp]
    {Form::Loadsd, 0, 2, 0, 5, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x55, 0x08}},  // movsd xmm2, qword ptr [rbp + 8]
    {Form::Loadsd, 0, 2, 0, 5, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x55, 0x80}},  // movsd xmm2, qword ptr [rbp - 128]
    {Form::Loadsd, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rbp + 74565]
    {Form::Loadsd, 0, 2, 0, 6, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x16}},  // movsd xmm2, qword ptr [rsi]
    {Form::Loadsd, 0, 2, 0, 6, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x56, 0x08}},  // movsd xmm2, qword ptr [rsi + 8]
    {Form::Loadsd, 0, 2, 0, 6, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x56, 0x80}},  // movsd xmm2, qword ptr [rsi - 128]
    {Form::Loadsd, 0, 2, 0, 6, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x96, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rsi + 74565]
    {Form::Loadsd, 0, 2, 0, 7, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x10, 0x17}},  // movsd xmm2, qword ptr [rdi]
    {Form::Loadsd, 0, 2, 0, 7, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x10, 0x57, 0x08}},  // movsd xmm2, qword ptr [rdi + 8]
    {Form::Loadsd, 0, 2, 0, 7, 255, 1, -128, 0, 5, {0xf2, 0x0f, 0x10, 0x57, 0x80}},  // movsd xmm2, qword ptr [rdi - 128]
    {Form::Loadsd, 0, 2, 0, 7, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x10, 0x97, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [rdi + 74565]
    {Form::Loadsd, 0, 2, 0, 8, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x10}},  // movsd xmm2, qword ptr [r8]
    {Form::Loadsd, 0, 2, 0, 8, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x50, 0x08}},  // movsd xmm2, qword ptr [r8 + 8]
    {Form::Loadsd, 0, 2, 0, 8, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x50, 0x80}},  // movsd xmm2, qword ptr [r8 - 128]
    {Form::Loadsd, 0, 2, 0, 8, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x90, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r8 + 74565]
    {Form::Loadsd, 0, 2, 0, 9, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x11}},  // movsd xmm2, qword ptr [r9]
    {Form::Loadsd, 0, 2, 0, 9, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x51, 0x08}},  // movsd xmm2, qword ptr [r9 + 8]
    {Form::Loadsd, 0, 2, 0, 9, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x51, 0x80}},  // movsd xmm2, qword ptr [r9 - 128]
    {Form::Loadsd, 0, 2, 0, 9, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x91, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r9 + 74565]
    {Form::Loadsd, 0, 2, 0, 10, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x12}},  // movsd xmm2, qword ptr [r10]
    {Form::Loadsd, 0, 2, 0, 10, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x52, 0x08}},  // movsd xmm2, qword ptr [r10 + 8]
    {Form::Loadsd, 0, 2, 0, 10, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x52, 0x80}},  // movsd xmm2, qword ptr [r10 - 128]
    {Form::Loadsd, 0, 2, 0, 10, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x92, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r10 + 74565]
    {Form::Loadsd, 0, 2, 0, 11, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x13}},  // movsd xmm2, qword ptr [r11]
    {Form::Loadsd, 0, 2, 0, 11, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x53, 0x08}},  // movsd xmm2, qword ptr [r11 + 8]
    {Form::Loadsd, 0, 2, 0, 11, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x53, 0x80}},  // movsd xmm2, qword ptr [r11 - 128]
    {Form::Loadsd, 0, 2, 0, 11, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x93, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r11 + 74565]
    {Form::Loadsd, 0, 2, 0, 12, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x14, 0x24}},  // movsd xmm2, qword ptr [r12]
    {Form::Loadsd, 0, 2, 0, 12, 255, 1, 8, 0, 7, {0xf2, 0x41, 0x0f, 0x10, 0x54, 0x24, 0x08}},  // movsd xmm2, qword ptr [r12 + 8]
    {Form::Loadsd, 0, 2, 0, 12, 255, 1, -128, 0, 7, {0xf2, 0x41, 0x0f, 0x10, 0x54, 0x24, 0x80}},  // movsd xmm2, qword ptr [r12 - 128]
    {Form::Loadsd, 0, 2, 0, 12, 255, 1, 74565, 0, 10, {0xf2, 0x41, 0x0f, 0x10, 0x94, 0x24, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r12 + 74565]
    {Form::Loadsd, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x55, 0x00}},  // movsd xmm2, qword ptr [r13]
    {Form::Loadsd, 0, 2, 0, 13, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x55, 0x08}},  // movsd xmm2, qword ptr [r13 + 8]
    {Form::Loadsd, 0, 2, 0, 13, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x55, 0x80}},  // movsd xmm2, qword ptr [r13 - 128]
    {Form::Loadsd, 0, 2, 0, 13, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r13 + 74565]
    {Form::Loadsd, 0, 2, 0, 14, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x16}},  // movsd xmm2, qword ptr [r14]
    {Form::Loadsd, 0, 2, 0, 14, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x56, 0x08}},  // movsd xmm2, qword ptr [r14 + 8]
    {Form::Loadsd, 0, 2, 0, 14, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x56, 0x80}},  // movsd xmm2, qword ptr [r14 - 128]
    {Form::Loadsd, 0, 2, 0, 14, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x96, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r14 + 74565]
    {Form::Loadsd, 0, 2, 0, 15, 255, 1, 0, 0, 5, {0xf2, 0x41, 0x0f, 0x10, 0x17}},  // movsd xmm2, qword ptr [r15]
    {Form::Loadsd, 0, 2, 0, 15, 255, 1, 8, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x57, 0x08}},  // movsd xmm2, qword ptr [r15 + 8]
    {Form::Loadsd, 0, 2, 0, 15, 255, 1, -128, 0, 6, {0xf2, 0x41, 0x0f, 0x10, 0x57, 0x80}},  // movsd xmm2, qword ptr [r15 - 128]
    {Form::Loadsd, 0, 2, 0, 15, 255, 1, 74565, 0, 9, {0xf2, 0x41, 0x0f, 0x10, 0x97, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm2, qword ptr [r15 + 74565]
    {Form::Loadsd, 0, 2, 0, 0, 0, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xc0, 0x10}},  // movsd xmm2, qword ptr [rax + rax*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 1, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xc8, 0x10}},  // movsd xmm2, qword ptr [rax + rcx*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 2, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xd0, 0x10}},  // movsd xmm2, qword ptr [rax + rdx*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 3, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xd8, 0x10}},  // movsd xmm2, qword ptr [rax + rbx*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 5, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xe8, 0x10}},  // movsd xmm2, qword ptr [rax + rbp*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 6, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xf0, 0x10}},  // movsd xmm2, qword ptr [rax + rsi*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 7, 8, 16, 0, 6, {0xf2, 0x0f, 0x10, 0x54, 0xf8, 0x10}},  // movsd xmm2, qword ptr [rax + rdi*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 8, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xc0, 0x10}},  // movsd xmm2, qword ptr [rax + r8*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 9, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xc8, 0x10}},  // movsd xmm2, qword ptr [rax + r9*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 10, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xd0, 0x10}},  // movsd xmm2, qword ptr [rax + r10*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 11, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xd8, 0x10}},  // movsd xmm2, qword ptr [rax + r11*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 12, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xe0, 0x10}},  // movsd xmm2, qword ptr [rax + r12*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 13, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xe8, 0x10}},  // movsd xmm2, qword ptr [rax + r13*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 14, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xf0, 0x10}},  // movsd xmm2, qword ptr [rax + r14*8 + 16]
    {Form::Loadsd, 0, 2, 0, 0, 15, 8, 16, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0xf8, 0x10}},  // movsd xmm2, qword ptr [rax + r15*8 + 16]
    {Form::Loadsd, 0, 2, 0, 12, 13, 1, -8, 0, 7, {0xf2, 0x43, 0x0f, 0x10, 0x54, 0x2c, 0xf8}},  // movsd xmm2, qword ptr [r12 + r13*1 - 8]
    {Form::Loadsd, 0, 2, 0, 12, 13, 2, -8, 0, 7, {0xf2, 0x43, 0x0f, 0x10, 0x54, 0x6c, 0xf8}},  // movsd xmm2, qword ptr [r12 + r13*2 - 8]
    {Form::Loadsd, 0, 2, 0, 12, 13, 4, -8, 0, 7, {0xf2, 0x43, 0x0f, 0x10, 0x54, 0xac, 0xf8}},  // movsd xmm2, qword ptr [r12 + r13*4 - 8]
    {Form::Loadsd, 0, 2, 0, 12, 13, 8, -8, 0, 7, {0xf2, 0x43, 0x0f, 0x10, 0x54, 0xec, 0xf8}},  // movsd xmm2, qword ptr [r12 + r13*8 - 8]
    {Form::Loadsd, 0, 2, 0, 4, 0, 1, 0, 0, 5, {0xf2, 0x0f, 0x10, 0x14, 0x04}},  // movsd xmm2, qword ptr [rsp + rax*1]
    {Form::Loadsd, 0, 2, 0, 5, 9, 4, 0, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0x8d, 0x00}},  // movsd xmm2, qword ptr [rbp + r9*4]
    {Form::Loadsd, 0, 2, 0, 13, 15, 8, 305419896, 0, 10, {0xf2, 0x43, 0x0f, 0x10, 0x94, 0xfd, 0x78, 0x56, 0x34, 0x12}},  // movsd xmm2, qword ptr [r13 + r15*8 + 305419896]
    {Form::Loadsd, 0, 2, 0, 4, 12, 2, 127, 0, 7, {0xf2, 0x42, 0x0f, 0x10, 0x54, 0x64, 0x7f}},  // movsd xmm2, qword ptr [rsp + r12*2 + 127]
    {Form::Loadsd, 0, 2, 0, 12, 5, 1, 128, 0, 10, {0xf2, 0x41, 0x0f, 0x10, 0x94, 0x2c, 0x80, 0x00, 0x00, 0x00}},  // movsd xmm2, qword ptr [r12 + rbp*1 + 128]
    {Form::Loadsd, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x10, 0x08}},  // movsd xmm9, qword ptr [rax]
    {Form::Loadsd, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x10, 0x4c, 0x24, 0x08}},  // movsd xmm9, qword ptr [rsp + 8]
    {Form::Loadsd, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x10, 0x4d, 0x00}},  // movsd xmm9, qword ptr [r13]
    {Form::Loadsd, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x10, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::Loadsd, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x10, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movsd xmm9, qword ptr [rbp + 74565]
    {Form::Storesd, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x43, 0x08}},  // movsd qword ptr [rbx + 8], xmm0
    {Form::Storesd, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x4b, 0x08}},  // movsd qword ptr [rbx + 8], xmm1
    {Form::Storesd, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x53, 0x08}},  // movsd qword ptr [rbx + 8], xmm2
    {Form::Storesd, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x5b, 0x08}},  // movsd qword ptr [rbx + 8], xmm3
    {Form::Storesd, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x63, 0x08}},  // movsd qword ptr [rbx + 8], xmm4
    {Form::Storesd, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x6b, 0x08}},  // movsd qword ptr [rbx + 8], xmm5
    {Form::Storesd, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x73, 0x08}},  // movsd qword ptr [rbx + 8], xmm6
    {Form::Storesd, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0xf2, 0x0f, 0x11, 0x7b, 0x08}},  // movsd qword ptr [rbx + 8], xmm7
    {Form::Storesd, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x43, 0x08}},  // movsd qword ptr [rbx + 8], xmm8
    {Form::Storesd, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x4b, 0x08}},  // movsd qword ptr [rbx + 8], xmm9
    {Form::Storesd, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x53, 0x08}},  // movsd qword ptr [rbx + 8], xmm10
    {Form::Storesd, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x5b, 0x08}},  // movsd qword ptr [rbx + 8], xmm11
    {Form::Storesd, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x63, 0x08}},  // movsd qword ptr [rbx + 8], xmm12
    {Form::Storesd, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x6b, 0x08}},  // movsd qword ptr [rbx + 8], xmm13
    {Form::Storesd, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x73, 0x08}},  // movsd qword ptr [rbx + 8], xmm14
    {Form::Storesd, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0xf2, 0x44, 0x0f, 0x11, 0x7b, 0x08}},  // movsd qword ptr [rbx + 8], xmm15
    {Form::Storesd, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0xf2, 0x0f, 0x11, 0x10}},  // movsd qword ptr [rax], xmm2
    {Form::Storesd, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0xf2, 0x0f, 0x11, 0x54, 0x24, 0x08}},  // movsd qword ptr [rsp + 8], xmm2
    {Form::Storesd, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x41, 0x0f, 0x11, 0x55, 0x00}},  // movsd qword ptr [r13], xmm2
    {Form::Storesd, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x43, 0x0f, 0x11, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsd qword ptr [r12 + r9*8 - 4096], xmm2
    {Form::Storesd, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0xf2, 0x0f, 0x11, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movsd qword ptr [rbp + 74565], xmm2
    {Form::Storesd, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0xf2, 0x44, 0x0f, 0x11, 0x08}},  // movsd qword ptr [rax], xmm9
    {Form::Storesd, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0xf2, 0x44, 0x0f, 0x11, 0x4c, 0x24, 0x08}},  // movsd qword ptr [rsp + 8], xmm9
    {Form::Storesd, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0xf2, 0x45, 0x0f, 0x11, 0x4d, 0x00}},  // movsd qword ptr [r13], xmm9
    {Form::Storesd, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0xf2, 0x47, 0x0f, 0x11, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movsd qword ptr [r12 + r9*8 - 4096], xmm9
    {Form::Storesd, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0xf2, 0x44, 0x0f, 0x11, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movsd qword ptr [rbp + 74565], xmm9
    {Form::MovlpdLoad, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x43, 0x08}},  // movlpd xmm0, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x4b, 0x08}},  // movlpd xmm1, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x53, 0x08}},  // movlpd xmm2, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x5b, 0x08}},  // movlpd xmm3, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x63, 0x08}},  // movlpd xmm4, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x6b, 0x08}},  // movlpd xmm5, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x73, 0x08}},  // movlpd xmm6, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x12, 0x7b, 0x08}},  // movlpd xmm7, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x43, 0x08}},  // movlpd xmm8, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x4b, 0x08}},  // movlpd xmm9, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x53, 0x08}},  // movlpd xmm10, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x5b, 0x08}},  // movlpd xmm11, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x63, 0x08}},  // movlpd xmm12, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x6b, 0x08}},  // movlpd xmm13, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x73, 0x08}},  // movlpd xmm14, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x12, 0x7b, 0x08}},  // movlpd xmm15, qword ptr [rbx + 8]
    {Form::MovlpdLoad, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x12, 0x10}},  // movlpd xmm2, qword ptr [rax]
    {Form::MovlpdLoad, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x0f, 0x12, 0x54, 0x24, 0x08}},  // movlpd xmm2, qword ptr [rsp + 8]
    {Form::MovlpdLoad, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x41, 0x0f, 0x12, 0x55, 0x00}},  // movlpd xmm2, qword ptr [r13]
    {Form::MovlpdLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x43, 0x0f, 0x12, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movlpd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::MovlpdLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x0f, 0x12, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movlpd xmm2, qword ptr [rbp + 74565]
    {Form::MovlpdLoad, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x12, 0x08}},  // movlpd xmm9, qword ptr [rax]
    {Form::MovlpdLoad, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0x66, 0x44, 0x0f, 0x12, 0x4c, 0x24, 0x08}},  // movlpd xmm9, qword ptr [rsp + 8]
    {Form::MovlpdLoad, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x45, 0x0f, 0x12, 0x4d, 0x00}},  // movlpd xmm9, qword ptr [r13]
    {Form::MovlpdLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x47, 0x0f, 0x12, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movlpd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::MovlpdLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0x66, 0x44, 0x0f, 0x12, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movlpd xmm9, qword ptr [rbp + 74565]
    {Form::MovhpdLoad, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x43, 0x08}},  // movhpd xmm0, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x4b, 0x08}},  // movhpd xmm1, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x53, 0x08}},  // movhpd xmm2, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x5b, 0x08}},  // movhpd xmm3, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x63, 0x08}},  // movhpd xmm4, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x6b, 0x08}},  // movhpd xmm5, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x73, 0x08}},  // movhpd xmm6, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x16, 0x7b, 0x08}},  // movhpd xmm7, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x43, 0x08}},  // movhpd xmm8, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x4b, 0x08}},  // movhpd xmm9, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x53, 0x08}},  // movhpd xmm10, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x5b, 0x08}},  // movhpd xmm11, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x63, 0x08}},  // movhpd xmm12, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x6b, 0x08}},  // movhpd xmm13, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x73, 0x08}},  // movhpd xmm14, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x16, 0x7b, 0x08}},  // movhpd xmm15, qword ptr [rbx + 8]
    {Form::MovhpdLoad, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x16, 0x10}},  // movhpd xmm2, qword ptr [rax]
    {Form::MovhpdLoad, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x0f, 0x16, 0x54, 0x24, 0x08}},  // movhpd xmm2, qword ptr [rsp + 8]
    {Form::MovhpdLoad, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x41, 0x0f, 0x16, 0x55, 0x00}},  // movhpd xmm2, qword ptr [r13]
    {Form::MovhpdLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x43, 0x0f, 0x16, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movhpd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::MovhpdLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x0f, 0x16, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movhpd xmm2, qword ptr [rbp + 74565]
    {Form::MovhpdLoad, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x16, 0x08}},  // movhpd xmm9, qword ptr [rax]
    {Form::MovhpdLoad, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0x66, 0x44, 0x0f, 0x16, 0x4c, 0x24, 0x08}},  // movhpd xmm9, qword ptr [rsp + 8]
    {Form::MovhpdLoad, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x45, 0x0f, 0x16, 0x4d, 0x00}},  // movhpd xmm9, qword ptr [r13]
    {Form::MovhpdLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x47, 0x0f, 0x16, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movhpd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::MovhpdLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0x66, 0x44, 0x0f, 0x16, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movhpd xmm9, qword ptr [rbp + 74565]
    {Form::MovhpdStore, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x43, 0x08}},  // movhpd qword ptr [rbx + 8], xmm0
    {Form::MovhpdStore, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x4b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm1
    {Form::MovhpdStore, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x53, 0x08}},  // movhpd qword ptr [rbx + 8], xmm2
    {Form::MovhpdStore, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x5b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm3
    {Form::MovhpdStore, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x63, 0x08}},  // movhpd qword ptr [rbx + 8], xmm4
    {Form::MovhpdStore, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x6b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm5
    {Form::MovhpdStore, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x73, 0x08}},  // movhpd qword ptr [rbx + 8], xmm6
    {Form::MovhpdStore, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x17, 0x7b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm7
    {Form::MovhpdStore, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x43, 0x08}},  // movhpd qword ptr [rbx + 8], xmm8
    {Form::MovhpdStore, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x4b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm9
    {Form::MovhpdStore, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x53, 0x08}},  // movhpd qword ptr [rbx + 8], xmm10
    {Form::MovhpdStore, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x5b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm11
    {Form::MovhpdStore, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x63, 0x08}},  // movhpd qword ptr [rbx + 8], xmm12
    {Form::MovhpdStore, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x6b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm13
    {Form::MovhpdStore, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x73, 0x08}},  // movhpd qword ptr [rbx + 8], xmm14
    {Form::MovhpdStore, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x17, 0x7b, 0x08}},  // movhpd qword ptr [rbx + 8], xmm15
    {Form::MovhpdStore, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x17, 0x10}},  // movhpd qword ptr [rax], xmm2
    {Form::MovhpdStore, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x0f, 0x17, 0x54, 0x24, 0x08}},  // movhpd qword ptr [rsp + 8], xmm2
    {Form::MovhpdStore, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x41, 0x0f, 0x17, 0x55, 0x00}},  // movhpd qword ptr [r13], xmm2
    {Form::MovhpdStore, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x43, 0x0f, 0x17, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movhpd qword ptr [r12 + r9*8 - 4096], xmm2
    {Form::MovhpdStore, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x0f, 0x17, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movhpd qword ptr [rbp + 74565], xmm2
    {Form::MovhpdStore, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x17, 0x08}},  // movhpd qword ptr [rax], xmm9
    {Form::MovhpdStore, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0x66, 0x44, 0x0f, 0x17, 0x4c, 0x24, 0x08}},  // movhpd qword ptr [rsp + 8], xmm9
    {Form::MovhpdStore, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x45, 0x0f, 0x17, 0x4d, 0x00}},  // movhpd qword ptr [r13], xmm9
    {Form::MovhpdStore, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x47, 0x0f, 0x17, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movhpd qword ptr [r12 + r9*8 - 4096], xmm9
    {Form::MovhpdStore, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0x66, 0x44, 0x0f, 0x17, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movhpd qword ptr [rbp + 74565], xmm9
    {Form::Loadupd, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x43, 0x08}},  // movups xmm0, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x4b, 0x08}},  // movups xmm1, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x53, 0x08}},  // movups xmm2, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x5b, 0x08}},  // movups xmm3, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x63, 0x08}},  // movups xmm4, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x6b, 0x08}},  // movups xmm5, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x73, 0x08}},  // movups xmm6, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x10, 0x7b, 0x08}},  // movups xmm7, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x43, 0x08}},  // movups xmm8, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x4b, 0x08}},  // movups xmm9, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x53, 0x08}},  // movups xmm10, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x5b, 0x08}},  // movups xmm11, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x63, 0x08}},  // movups xmm12, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x6b, 0x08}},  // movups xmm13, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x73, 0x08}},  // movups xmm14, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x10, 0x7b, 0x08}},  // movups xmm15, xmmword ptr [rbx + 8]
    {Form::Loadupd, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0x10, 0x10}},  // movups xmm2, xmmword ptr [rax]
    {Form::Loadupd, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0x10, 0x54, 0x24, 0x08}},  // movups xmm2, xmmword ptr [rsp + 8]
    {Form::Loadupd, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0x10, 0x55, 0x00}},  // movups xmm2, xmmword ptr [r13]
    {Form::Loadupd, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0x10, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movups xmm2, xmmword ptr [r12 + r9*8 - 4096]
    {Form::Loadupd, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0x10, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movups xmm2, xmmword ptr [rbp + 74565]
    {Form::Loadupd, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x10, 0x08}},  // movups xmm9, xmmword ptr [rax]
    {Form::Loadupd, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0x10, 0x4c, 0x24, 0x08}},  // movups xmm9, xmmword ptr [rsp + 8]
    {Form::Loadupd, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0x10, 0x4d, 0x00}},  // movups xmm9, xmmword ptr [r13]
    {Form::Loadupd, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0x10, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movups xmm9, xmmword ptr [r12 + r9*8 - 4096]
    {Form::Loadupd, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0x10, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movups xmm9, xmmword ptr [rbp + 74565]
    {Form::Storeupd, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x43, 0x08}},  // movups xmmword ptr [rbx + 8], xmm0
    {Form::Storeupd, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x4b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm1
    {Form::Storeupd, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x53, 0x08}},  // movups xmmword ptr [rbx + 8], xmm2
    {Form::Storeupd, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x5b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm3
    {Form::Storeupd, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x63, 0x08}},  // movups xmmword ptr [rbx + 8], xmm4
    {Form::Storeupd, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x6b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm5
    {Form::Storeupd, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x73, 0x08}},  // movups xmmword ptr [rbx + 8], xmm6
    {Form::Storeupd, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x11, 0x7b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm7
    {Form::Storeupd, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x43, 0x08}},  // movups xmmword ptr [rbx + 8], xmm8
    {Form::Storeupd, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x4b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm9
    {Form::Storeupd, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x53, 0x08}},  // movups xmmword ptr [rbx + 8], xmm10
    {Form::Storeupd, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x5b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm11
    {Form::Storeupd, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x63, 0x08}},  // movups xmmword ptr [rbx + 8], xmm12
    {Form::Storeupd, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x6b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm13
    {Form::Storeupd, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x73, 0x08}},  // movups xmmword ptr [rbx + 8], xmm14
    {Form::Storeupd, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x11, 0x7b, 0x08}},  // movups xmmword ptr [rbx + 8], xmm15
    {Form::Storeupd, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0x11, 0x10}},  // movups xmmword ptr [rax], xmm2
    {Form::Storeupd, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0x11, 0x54, 0x24, 0x08}},  // movups xmmword ptr [rsp + 8], xmm2
    {Form::Storeupd, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0x11, 0x55, 0x00}},  // movups xmmword ptr [r13], xmm2
    {Form::Storeupd, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0x11, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movups xmmword ptr [r12 + r9*8 - 4096], xmm2
    {Form::Storeupd, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0x11, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movups xmmword ptr [rbp + 74565], xmm2
    {Form::Storeupd, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x11, 0x08}},  // movups xmmword ptr [rax], xmm9
    {Form::Storeupd, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0x11, 0x4c, 0x24, 0x08}},  // movups xmmword ptr [rsp + 8], xmm9
    {Form::Storeupd, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0x11, 0x4d, 0x00}},  // movups xmmword ptr [r13], xmm9
    {Form::Storeupd, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0x11, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movups xmmword ptr [r12 + r9*8 - 4096], xmm9
    {Form::Storeupd, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0x11, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movups xmmword ptr [rbp + 74565], xmm9
    {Form::Loadapd, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x43, 0x08}},  // movaps xmm0, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x4b, 0x08}},  // movaps xmm1, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x53, 0x08}},  // movaps xmm2, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x5b, 0x08}},  // movaps xmm3, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x63, 0x08}},  // movaps xmm4, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x6b, 0x08}},  // movaps xmm5, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x73, 0x08}},  // movaps xmm6, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x28, 0x7b, 0x08}},  // movaps xmm7, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x43, 0x08}},  // movaps xmm8, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x4b, 0x08}},  // movaps xmm9, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x53, 0x08}},  // movaps xmm10, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x5b, 0x08}},  // movaps xmm11, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x63, 0x08}},  // movaps xmm12, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x6b, 0x08}},  // movaps xmm13, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x73, 0x08}},  // movaps xmm14, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x28, 0x7b, 0x08}},  // movaps xmm15, xmmword ptr [rbx + 8]
    {Form::Loadapd, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0x28, 0x10}},  // movaps xmm2, xmmword ptr [rax]
    {Form::Loadapd, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0x28, 0x54, 0x24, 0x08}},  // movaps xmm2, xmmword ptr [rsp + 8]
    {Form::Loadapd, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0x28, 0x55, 0x00}},  // movaps xmm2, xmmword ptr [r13]
    {Form::Loadapd, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0x28, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movaps xmm2, xmmword ptr [r12 + r9*8 - 4096]
    {Form::Loadapd, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0x28, 0x95, 0x45, 0x23, 0x01, 0x00}},  // movaps xmm2, xmmword ptr [rbp + 74565]
    {Form::Loadapd, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x28, 0x08}},  // movaps xmm9, xmmword ptr [rax]
    {Form::Loadapd, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0x28, 0x4c, 0x24, 0x08}},  // movaps xmm9, xmmword ptr [rsp + 8]
    {Form::Loadapd, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0x28, 0x4d, 0x00}},  // movaps xmm9, xmmword ptr [r13]
    {Form::Loadapd, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0x28, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // movaps xmm9, xmmword ptr [r12 + r9*8 - 4096]
    {Form::Loadapd, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0x28, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // movaps xmm9, xmmword ptr [rbp + 74565]
    {Form::UcomisdLoad, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x43, 0x08}},  // ucomisd xmm0, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x4b, 0x08}},  // ucomisd xmm1, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x53, 0x08}},  // ucomisd xmm2, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x5b, 0x08}},  // ucomisd xmm3, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x63, 0x08}},  // ucomisd xmm4, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x6b, 0x08}},  // ucomisd xmm5, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x73, 0x08}},  // ucomisd xmm6, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x2e, 0x7b, 0x08}},  // ucomisd xmm7, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x43, 0x08}},  // ucomisd xmm8, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x4b, 0x08}},  // ucomisd xmm9, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x53, 0x08}},  // ucomisd xmm10, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x5b, 0x08}},  // ucomisd xmm11, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x63, 0x08}},  // ucomisd xmm12, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x6b, 0x08}},  // ucomisd xmm13, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x73, 0x08}},  // ucomisd xmm14, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x2e, 0x7b, 0x08}},  // ucomisd xmm15, qword ptr [rbx + 8]
    {Form::UcomisdLoad, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x2e, 0x10}},  // ucomisd xmm2, qword ptr [rax]
    {Form::UcomisdLoad, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x0f, 0x2e, 0x54, 0x24, 0x08}},  // ucomisd xmm2, qword ptr [rsp + 8]
    {Form::UcomisdLoad, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x41, 0x0f, 0x2e, 0x55, 0x00}},  // ucomisd xmm2, qword ptr [r13]
    {Form::UcomisdLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x43, 0x0f, 0x2e, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // ucomisd xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::UcomisdLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x0f, 0x2e, 0x95, 0x45, 0x23, 0x01, 0x00}},  // ucomisd xmm2, qword ptr [rbp + 74565]
    {Form::UcomisdLoad, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x2e, 0x08}},  // ucomisd xmm9, qword ptr [rax]
    {Form::UcomisdLoad, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0x66, 0x44, 0x0f, 0x2e, 0x4c, 0x24, 0x08}},  // ucomisd xmm9, qword ptr [rsp + 8]
    {Form::UcomisdLoad, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x45, 0x0f, 0x2e, 0x4d, 0x00}},  // ucomisd xmm9, qword ptr [r13]
    {Form::UcomisdLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x47, 0x0f, 0x2e, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // ucomisd xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::UcomisdLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0x66, 0x44, 0x0f, 0x2e, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // ucomisd xmm9, qword ptr [rbp + 74565]
    {Form::AndpdLoad, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x43, 0x08}},  // andpd xmm0, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x4b, 0x08}},  // andpd xmm1, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x53, 0x08}},  // andpd xmm2, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x5b, 0x08}},  // andpd xmm3, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x63, 0x08}},  // andpd xmm4, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x6b, 0x08}},  // andpd xmm5, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x73, 0x08}},  // andpd xmm6, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0x66, 0x0f, 0x54, 0x7b, 0x08}},  // andpd xmm7, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 8, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x43, 0x08}},  // andpd xmm8, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 9, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x4b, 0x08}},  // andpd xmm9, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 10, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x53, 0x08}},  // andpd xmm10, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 11, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x5b, 0x08}},  // andpd xmm11, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 12, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x63, 0x08}},  // andpd xmm12, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 13, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x6b, 0x08}},  // andpd xmm13, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 14, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x73, 0x08}},  // andpd xmm14, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 15, 0, 3, 255, 1, 8, 0, 6, {0x66, 0x44, 0x0f, 0x54, 0x7b, 0x08}},  // andpd xmm15, xmmword ptr [rbx + 8]
    {Form::AndpdLoad, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0x66, 0x0f, 0x54, 0x10}},  // andpd xmm2, xmmword ptr [rax]
    {Form::AndpdLoad, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0x66, 0x0f, 0x54, 0x54, 0x24, 0x08}},  // andpd xmm2, xmmword ptr [rsp + 8]
    {Form::AndpdLoad, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x41, 0x0f, 0x54, 0x55, 0x00}},  // andpd xmm2, xmmword ptr [r13]
    {Form::AndpdLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x43, 0x0f, 0x54, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // andpd xmm2, xmmword ptr [r12 + r9*8 - 4096]
    {Form::AndpdLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0x66, 0x0f, 0x54, 0x95, 0x45, 0x23, 0x01, 0x00}},  // andpd xmm2, xmmword ptr [rbp + 74565]
    {Form::AndpdLoad, 0, 9, 0, 0, 255, 1, 0, 0, 5, {0x66, 0x44, 0x0f, 0x54, 0x08}},  // andpd xmm9, xmmword ptr [rax]
    {Form::AndpdLoad, 0, 9, 0, 4, 255, 1, 8, 0, 7, {0x66, 0x44, 0x0f, 0x54, 0x4c, 0x24, 0x08}},  // andpd xmm9, xmmword ptr [rsp + 8]
    {Form::AndpdLoad, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0x66, 0x45, 0x0f, 0x54, 0x4d, 0x00}},  // andpd xmm9, xmmword ptr [r13]
    {Form::AndpdLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0x66, 0x47, 0x0f, 0x54, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // andpd xmm9, xmmword ptr [r12 + r9*8 - 4096]
    {Form::AndpdLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 9, {0x66, 0x44, 0x0f, 0x54, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // andpd xmm9, xmmword ptr [rbp + 74565]
    {Form::XorpdLoad, 0, 0, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x43, 0x08}},  // xorps xmm0, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 1, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x4b, 0x08}},  // xorps xmm1, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 2, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x53, 0x08}},  // xorps xmm2, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 3, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x5b, 0x08}},  // xorps xmm3, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 4, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x63, 0x08}},  // xorps xmm4, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 5, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x6b, 0x08}},  // xorps xmm5, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 6, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x73, 0x08}},  // xorps xmm6, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 7, 0, 3, 255, 1, 8, 0, 4, {0x0f, 0x57, 0x7b, 0x08}},  // xorps xmm7, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x43, 0x08}},  // xorps xmm8, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x4b, 0x08}},  // xorps xmm9, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x53, 0x08}},  // xorps xmm10, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x5b, 0x08}},  // xorps xmm11, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x63, 0x08}},  // xorps xmm12, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x6b, 0x08}},  // xorps xmm13, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x73, 0x08}},  // xorps xmm14, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0x44, 0x0f, 0x57, 0x7b, 0x08}},  // xorps xmm15, xmmword ptr [rbx + 8]
    {Form::XorpdLoad, 0, 2, 0, 0, 255, 1, 0, 0, 3, {0x0f, 0x57, 0x10}},  // xorps xmm2, xmmword ptr [rax]
    {Form::XorpdLoad, 0, 2, 0, 4, 255, 1, 8, 0, 5, {0x0f, 0x57, 0x54, 0x24, 0x08}},  // xorps xmm2, xmmword ptr [rsp + 8]
    {Form::XorpdLoad, 0, 2, 0, 13, 255, 1, 0, 0, 5, {0x41, 0x0f, 0x57, 0x55, 0x00}},  // xorps xmm2, xmmword ptr [r13]
    {Form::XorpdLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 9, {0x43, 0x0f, 0x57, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xorps xmm2, xmmword ptr [r12 + r9*8 - 4096]
    {Form::XorpdLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 7, {0x0f, 0x57, 0x95, 0x45, 0x23, 0x01, 0x00}},  // xorps xmm2, xmmword ptr [rbp + 74565]
    {Form::XorpdLoad, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0x44, 0x0f, 0x57, 0x08}},  // xorps xmm9, xmmword ptr [rax]
    {Form::XorpdLoad, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0x44, 0x0f, 0x57, 0x4c, 0x24, 0x08}},  // xorps xmm9, xmmword ptr [rsp + 8]
    {Form::XorpdLoad, 0, 9, 0, 13, 255, 1, 0, 0, 5, {0x45, 0x0f, 0x57, 0x4d, 0x00}},  // xorps xmm9, xmmword ptr [r13]
    {Form::XorpdLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 9, {0x47, 0x0f, 0x57, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // xorps xmm9, xmmword ptr [r12 + r9*8 - 4096]
    {Form::XorpdLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0x44, 0x0f, 0x57, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // xorps xmm9, xmmword ptr [rbp + 74565]
    {Form::Three, 0, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x58, 0xc2}},  // vaddps xmm0, xmm1, xmm2
    {Form::Three, 0, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x58, 0xdc}},  // vaddps xmm3, xmm3, xmm4
    {Form::Three, 0, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x58, 0xed}},  // vaddps xmm5, xmm6, xmm5
    {Form::Three, 0, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x58, 0xff}},  // vaddps xmm7, xmm7, xmm7
    {Form::Three, 0, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x58, 0xcb}},  // vaddps xmm9, xmm2, xmm3
    {Form::Three, 0, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x58, 0xe1}},  // vaddps xmm4, xmm10, xmm1
    {Form::Three, 0, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x58, 0xe6}},  // vaddps xmm12, xmm13, xmm14
    {Form::Three, 0, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x58, 0xc7}},  // vaddps xmm8, xmm8, xmm15
    {Form::Three, 0, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x58, 0xc9}},  // vaddps xmm1, xmm15, xmm9
    {Form::Three, 0, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x58, 0xfb}},  // vaddps xmm15, xmm11, xmm11
    {Form::Three, 1, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x5c, 0xc2}},  // vsubps xmm0, xmm1, xmm2
    {Form::Three, 1, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x5c, 0xdc}},  // vsubps xmm3, xmm3, xmm4
    {Form::Three, 1, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x5c, 0xed}},  // vsubps xmm5, xmm6, xmm5
    {Form::Three, 1, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x5c, 0xff}},  // vsubps xmm7, xmm7, xmm7
    {Form::Three, 1, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x5c, 0xcb}},  // vsubps xmm9, xmm2, xmm3
    {Form::Three, 1, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x5c, 0xe1}},  // vsubps xmm4, xmm10, xmm1
    {Form::Three, 1, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x5c, 0xe6}},  // vsubps xmm12, xmm13, xmm14
    {Form::Three, 1, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x5c, 0xc7}},  // vsubps xmm8, xmm8, xmm15
    {Form::Three, 1, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x5c, 0xc9}},  // vsubps xmm1, xmm15, xmm9
    {Form::Three, 1, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x5c, 0xfb}},  // vsubps xmm15, xmm11, xmm11
    {Form::Three, 1, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x5c, 0xd4}},  // vsubps xmm2, xmm1, xmm12
    {Form::Three, 1, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x5c, 0xd8}},  // vsubps xmm11, xmm4, xmm8
    {Form::Three, 2, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x59, 0xc2}},  // vmulps xmm0, xmm1, xmm2
    {Form::Three, 2, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x59, 0xdc}},  // vmulps xmm3, xmm3, xmm4
    {Form::Three, 2, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x59, 0xed}},  // vmulps xmm5, xmm6, xmm5
    {Form::Three, 2, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x59, 0xff}},  // vmulps xmm7, xmm7, xmm7
    {Form::Three, 2, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x59, 0xcb}},  // vmulps xmm9, xmm2, xmm3
    {Form::Three, 2, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x59, 0xe1}},  // vmulps xmm4, xmm10, xmm1
    {Form::Three, 2, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x59, 0xe6}},  // vmulps xmm12, xmm13, xmm14
    {Form::Three, 2, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x59, 0xc7}},  // vmulps xmm8, xmm8, xmm15
    {Form::Three, 2, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x59, 0xc9}},  // vmulps xmm1, xmm15, xmm9
    {Form::Three, 2, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x59, 0xfb}},  // vmulps xmm15, xmm11, xmm11
    {Form::Three, 3, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x5e, 0xc2}},  // vdivps xmm0, xmm1, xmm2
    {Form::Three, 3, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x5e, 0xdc}},  // vdivps xmm3, xmm3, xmm4
    {Form::Three, 3, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x5e, 0xed}},  // vdivps xmm5, xmm6, xmm5
    {Form::Three, 3, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x5e, 0xff}},  // vdivps xmm7, xmm7, xmm7
    {Form::Three, 3, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x5e, 0xcb}},  // vdivps xmm9, xmm2, xmm3
    {Form::Three, 3, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x5e, 0xe1}},  // vdivps xmm4, xmm10, xmm1
    {Form::Three, 3, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x5e, 0xe6}},  // vdivps xmm12, xmm13, xmm14
    {Form::Three, 3, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x5e, 0xc7}},  // vdivps xmm8, xmm8, xmm15
    {Form::Three, 3, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x5e, 0xc9}},  // vdivps xmm1, xmm15, xmm9
    {Form::Three, 3, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x5e, 0xfb}},  // vdivps xmm15, xmm11, xmm11
    {Form::Three, 3, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x5e, 0xd4}},  // vdivps xmm2, xmm1, xmm12
    {Form::Three, 3, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x5e, 0xd8}},  // vdivps xmm11, xmm4, xmm8
    {Form::Three, 4, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x5d, 0xc2}},  // vminps xmm0, xmm1, xmm2
    {Form::Three, 4, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x5d, 0xdc}},  // vminps xmm3, xmm3, xmm4
    {Form::Three, 4, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x5d, 0xed}},  // vminps xmm5, xmm6, xmm5
    {Form::Three, 4, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x5d, 0xff}},  // vminps xmm7, xmm7, xmm7
    {Form::Three, 4, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x5d, 0xcb}},  // vminps xmm9, xmm2, xmm3
    {Form::Three, 4, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x5d, 0xe1}},  // vminps xmm4, xmm10, xmm1
    {Form::Three, 4, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x5d, 0xe6}},  // vminps xmm12, xmm13, xmm14
    {Form::Three, 4, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x5d, 0xc7}},  // vminps xmm8, xmm8, xmm15
    {Form::Three, 4, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x5d, 0xc9}},  // vminps xmm1, xmm15, xmm9
    {Form::Three, 4, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x5d, 0xfb}},  // vminps xmm15, xmm11, xmm11
    {Form::Three, 5, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x5f, 0xc2}},  // vmaxps xmm0, xmm1, xmm2
    {Form::Three, 5, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x5f, 0xdc}},  // vmaxps xmm3, xmm3, xmm4
    {Form::Three, 5, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x5f, 0xed}},  // vmaxps xmm5, xmm6, xmm5
    {Form::Three, 5, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x5f, 0xff}},  // vmaxps xmm7, xmm7, xmm7
    {Form::Three, 5, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x5f, 0xcb}},  // vmaxps xmm9, xmm2, xmm3
    {Form::Three, 5, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x5f, 0xe1}},  // vmaxps xmm4, xmm10, xmm1
    {Form::Three, 5, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x5f, 0xe6}},  // vmaxps xmm12, xmm13, xmm14
    {Form::Three, 5, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x5f, 0xc7}},  // vmaxps xmm8, xmm8, xmm15
    {Form::Three, 5, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x5f, 0xc9}},  // vmaxps xmm1, xmm15, xmm9
    {Form::Three, 5, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x5f, 0xfb}},  // vmaxps xmm15, xmm11, xmm11
    {Form::Three, 6, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x58, 0xc2}},  // vaddpd xmm0, xmm1, xmm2
    {Form::Three, 6, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x58, 0xdc}},  // vaddpd xmm3, xmm3, xmm4
    {Form::Three, 6, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x58, 0xed}},  // vaddpd xmm5, xmm6, xmm5
    {Form::Three, 6, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x58, 0xff}},  // vaddpd xmm7, xmm7, xmm7
    {Form::Three, 6, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x58, 0xcb}},  // vaddpd xmm9, xmm2, xmm3
    {Form::Three, 6, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x58, 0xe1}},  // vaddpd xmm4, xmm10, xmm1
    {Form::Three, 6, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x58, 0xe6}},  // vaddpd xmm12, xmm13, xmm14
    {Form::Three, 6, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x58, 0xc7}},  // vaddpd xmm8, xmm8, xmm15
    {Form::Three, 6, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x58, 0xc9}},  // vaddpd xmm1, xmm15, xmm9
    {Form::Three, 6, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x58, 0xfb}},  // vaddpd xmm15, xmm11, xmm11
    {Form::Three, 7, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x5c, 0xc2}},  // vsubpd xmm0, xmm1, xmm2
    {Form::Three, 7, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x5c, 0xdc}},  // vsubpd xmm3, xmm3, xmm4
    {Form::Three, 7, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x5c, 0xed}},  // vsubpd xmm5, xmm6, xmm5
    {Form::Three, 7, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x5c, 0xff}},  // vsubpd xmm7, xmm7, xmm7
    {Form::Three, 7, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x5c, 0xcb}},  // vsubpd xmm9, xmm2, xmm3
    {Form::Three, 7, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x5c, 0xe1}},  // vsubpd xmm4, xmm10, xmm1
    {Form::Three, 7, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x5c, 0xe6}},  // vsubpd xmm12, xmm13, xmm14
    {Form::Three, 7, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x5c, 0xc7}},  // vsubpd xmm8, xmm8, xmm15
    {Form::Three, 7, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x5c, 0xc9}},  // vsubpd xmm1, xmm15, xmm9
    {Form::Three, 7, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x5c, 0xfb}},  // vsubpd xmm15, xmm11, xmm11
    {Form::Three, 7, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x5c, 0xd4}},  // vsubpd xmm2, xmm1, xmm12
    {Form::Three, 7, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x5c, 0xd8}},  // vsubpd xmm11, xmm4, xmm8
    {Form::Three, 8, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x59, 0xc2}},  // vmulpd xmm0, xmm1, xmm2
    {Form::Three, 8, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x59, 0xdc}},  // vmulpd xmm3, xmm3, xmm4
    {Form::Three, 8, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x59, 0xed}},  // vmulpd xmm5, xmm6, xmm5
    {Form::Three, 8, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x59, 0xff}},  // vmulpd xmm7, xmm7, xmm7
    {Form::Three, 8, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x59, 0xcb}},  // vmulpd xmm9, xmm2, xmm3
    {Form::Three, 8, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x59, 0xe1}},  // vmulpd xmm4, xmm10, xmm1
    {Form::Three, 8, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x59, 0xe6}},  // vmulpd xmm12, xmm13, xmm14
    {Form::Three, 8, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x59, 0xc7}},  // vmulpd xmm8, xmm8, xmm15
    {Form::Three, 8, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x59, 0xc9}},  // vmulpd xmm1, xmm15, xmm9
    {Form::Three, 8, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x59, 0xfb}},  // vmulpd xmm15, xmm11, xmm11
    {Form::Three, 9, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x5e, 0xc2}},  // vdivpd xmm0, xmm1, xmm2
    {Form::Three, 9, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x5e, 0xdc}},  // vdivpd xmm3, xmm3, xmm4
    {Form::Three, 9, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x5e, 0xed}},  // vdivpd xmm5, xmm6, xmm5
    {Form::Three, 9, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x5e, 0xff}},  // vdivpd xmm7, xmm7, xmm7
    {Form::Three, 9, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x5e, 0xcb}},  // vdivpd xmm9, xmm2, xmm3
    {Form::Three, 9, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x5e, 0xe1}},  // vdivpd xmm4, xmm10, xmm1
    {Form::Three, 9, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x5e, 0xe6}},  // vdivpd xmm12, xmm13, xmm14
    {Form::Three, 9, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x5e, 0xc7}},  // vdivpd xmm8, xmm8, xmm15
    {Form::Three, 9, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x5e, 0xc9}},  // vdivpd xmm1, xmm15, xmm9
    {Form::Three, 9, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x5e, 0xfb}},  // vdivpd xmm15, xmm11, xmm11
    {Form::Three, 9, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x5e, 0xd4}},  // vdivpd xmm2, xmm1, xmm12
    {Form::Three, 9, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x5e, 0xd8}},  // vdivpd xmm11, xmm4, xmm8
    {Form::Three, 10, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x58, 0xc2}},  // vaddsd xmm0, xmm1, xmm2
    {Form::Three, 10, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x58, 0xdc}},  // vaddsd xmm3, xmm3, xmm4
    {Form::Three, 10, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x58, 0xed}},  // vaddsd xmm5, xmm6, xmm5
    {Form::Three, 10, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x58, 0xff}},  // vaddsd xmm7, xmm7, xmm7
    {Form::Three, 10, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x58, 0xcb}},  // vaddsd xmm9, xmm2, xmm3
    {Form::Three, 10, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x58, 0xe1}},  // vaddsd xmm4, xmm10, xmm1
    {Form::Three, 10, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x58, 0xe6}},  // vaddsd xmm12, xmm13, xmm14
    {Form::Three, 10, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x58, 0xc7}},  // vaddsd xmm8, xmm8, xmm15
    {Form::Three, 10, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x58, 0xc9}},  // vaddsd xmm1, xmm15, xmm9
    {Form::Three, 10, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x58, 0xfb}},  // vaddsd xmm15, xmm11, xmm11
    {Form::Three, 11, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x5c, 0xc2}},  // vsubsd xmm0, xmm1, xmm2
    {Form::Three, 11, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x5c, 0xdc}},  // vsubsd xmm3, xmm3, xmm4
    {Form::Three, 11, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x5c, 0xed}},  // vsubsd xmm5, xmm6, xmm5
    {Form::Three, 11, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x5c, 0xff}},  // vsubsd xmm7, xmm7, xmm7
    {Form::Three, 11, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x5c, 0xcb}},  // vsubsd xmm9, xmm2, xmm3
    {Form::Three, 11, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x5c, 0xe1}},  // vsubsd xmm4, xmm10, xmm1
    {Form::Three, 11, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x5c, 0xe6}},  // vsubsd xmm12, xmm13, xmm14
    {Form::Three, 11, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x5c, 0xc7}},  // vsubsd xmm8, xmm8, xmm15
    {Form::Three, 11, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x5c, 0xc9}},  // vsubsd xmm1, xmm15, xmm9
    {Form::Three, 11, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x5c, 0xfb}},  // vsubsd xmm15, xmm11, xmm11
    {Form::Three, 11, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x73, 0x5c, 0xd4}},  // vsubsd xmm2, xmm1, xmm12
    {Form::Three, 11, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x5b, 0x5c, 0xd8}},  // vsubsd xmm11, xmm4, xmm8
    {Form::Three, 12, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x59, 0xc2}},  // vmulsd xmm0, xmm1, xmm2
    {Form::Three, 12, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x59, 0xdc}},  // vmulsd xmm3, xmm3, xmm4
    {Form::Three, 12, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x59, 0xed}},  // vmulsd xmm5, xmm6, xmm5
    {Form::Three, 12, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x59, 0xff}},  // vmulsd xmm7, xmm7, xmm7
    {Form::Three, 12, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x59, 0xcb}},  // vmulsd xmm9, xmm2, xmm3
    {Form::Three, 12, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x59, 0xe1}},  // vmulsd xmm4, xmm10, xmm1
    {Form::Three, 12, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x59, 0xe6}},  // vmulsd xmm12, xmm13, xmm14
    {Form::Three, 12, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x59, 0xc7}},  // vmulsd xmm8, xmm8, xmm15
    {Form::Three, 12, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x59, 0xc9}},  // vmulsd xmm1, xmm15, xmm9
    {Form::Three, 12, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x59, 0xfb}},  // vmulsd xmm15, xmm11, xmm11
    {Form::Three, 13, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x5e, 0xc2}},  // vdivsd xmm0, xmm1, xmm2
    {Form::Three, 13, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x5e, 0xdc}},  // vdivsd xmm3, xmm3, xmm4
    {Form::Three, 13, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x5e, 0xed}},  // vdivsd xmm5, xmm6, xmm5
    {Form::Three, 13, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x5e, 0xff}},  // vdivsd xmm7, xmm7, xmm7
    {Form::Three, 13, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x5e, 0xcb}},  // vdivsd xmm9, xmm2, xmm3
    {Form::Three, 13, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x5e, 0xe1}},  // vdivsd xmm4, xmm10, xmm1
    {Form::Three, 13, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x5e, 0xe6}},  // vdivsd xmm12, xmm13, xmm14
    {Form::Three, 13, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x5e, 0xc7}},  // vdivsd xmm8, xmm8, xmm15
    {Form::Three, 13, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x5e, 0xc9}},  // vdivsd xmm1, xmm15, xmm9
    {Form::Three, 13, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x5e, 0xfb}},  // vdivsd xmm15, xmm11, xmm11
    {Form::Three, 13, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x73, 0x5e, 0xd4}},  // vdivsd xmm2, xmm1, xmm12
    {Form::Three, 13, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x5b, 0x5e, 0xd8}},  // vdivsd xmm11, xmm4, xmm8
    {Form::Three, 14, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x5d, 0xc2}},  // vminsd xmm0, xmm1, xmm2
    {Form::Three, 14, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x5d, 0xdc}},  // vminsd xmm3, xmm3, xmm4
    {Form::Three, 14, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x5d, 0xed}},  // vminsd xmm5, xmm6, xmm5
    {Form::Three, 14, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x5d, 0xff}},  // vminsd xmm7, xmm7, xmm7
    {Form::Three, 14, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x5d, 0xcb}},  // vminsd xmm9, xmm2, xmm3
    {Form::Three, 14, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x5d, 0xe1}},  // vminsd xmm4, xmm10, xmm1
    {Form::Three, 14, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x5d, 0xe6}},  // vminsd xmm12, xmm13, xmm14
    {Form::Three, 14, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x5d, 0xc7}},  // vminsd xmm8, xmm8, xmm15
    {Form::Three, 14, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x5d, 0xc9}},  // vminsd xmm1, xmm15, xmm9
    {Form::Three, 14, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x5d, 0xfb}},  // vminsd xmm15, xmm11, xmm11
    {Form::Three, 15, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x5f, 0xc2}},  // vmaxsd xmm0, xmm1, xmm2
    {Form::Three, 15, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x5f, 0xdc}},  // vmaxsd xmm3, xmm3, xmm4
    {Form::Three, 15, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x5f, 0xed}},  // vmaxsd xmm5, xmm6, xmm5
    {Form::Three, 15, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x5f, 0xff}},  // vmaxsd xmm7, xmm7, xmm7
    {Form::Three, 15, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x5f, 0xcb}},  // vmaxsd xmm9, xmm2, xmm3
    {Form::Three, 15, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x5f, 0xe1}},  // vmaxsd xmm4, xmm10, xmm1
    {Form::Three, 15, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x5f, 0xe6}},  // vmaxsd xmm12, xmm13, xmm14
    {Form::Three, 15, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x5f, 0xc7}},  // vmaxsd xmm8, xmm8, xmm15
    {Form::Three, 15, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x5f, 0xc9}},  // vmaxsd xmm1, xmm15, xmm9
    {Form::Three, 15, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x5f, 0xfb}},  // vmaxsd xmm15, xmm11, xmm11
    {Form::Three, 16, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x51, 0xc2}},  // vsqrtsd xmm0, xmm1, xmm2
    {Form::Three, 16, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x51, 0xdc}},  // vsqrtsd xmm3, xmm3, xmm4
    {Form::Three, 16, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x51, 0xed}},  // vsqrtsd xmm5, xmm6, xmm5
    {Form::Three, 16, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x51, 0xff}},  // vsqrtsd xmm7, xmm7, xmm7
    {Form::Three, 16, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x51, 0xcb}},  // vsqrtsd xmm9, xmm2, xmm3
    {Form::Three, 16, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x51, 0xe1}},  // vsqrtsd xmm4, xmm10, xmm1
    {Form::Three, 16, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x51, 0xe6}},  // vsqrtsd xmm12, xmm13, xmm14
    {Form::Three, 16, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x51, 0xc7}},  // vsqrtsd xmm8, xmm8, xmm15
    {Form::Three, 16, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x03, 0x51, 0xc9}},  // vsqrtsd xmm1, xmm15, xmm9
    {Form::Three, 16, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x51, 0xfb}},  // vsqrtsd xmm15, xmm11, xmm11
    {Form::Three, 16, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x73, 0x51, 0xd4}},  // vsqrtsd xmm2, xmm1, xmm12
    {Form::Three, 16, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x5b, 0x51, 0xd8}},  // vsqrtsd xmm11, xmm4, xmm8
    {Form::Three, 17, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x57, 0xc2}},  // vxorps xmm0, xmm1, xmm2
    {Form::Three, 17, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x57, 0xdc}},  // vxorps xmm3, xmm3, xmm4
    {Form::Three, 17, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x57, 0xed}},  // vxorps xmm5, xmm6, xmm5
    {Form::Three, 17, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x57, 0xff}},  // vxorps xmm7, xmm7, xmm7
    {Form::Three, 17, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x57, 0xcb}},  // vxorps xmm9, xmm2, xmm3
    {Form::Three, 17, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x57, 0xe1}},  // vxorps xmm4, xmm10, xmm1
    {Form::Three, 17, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x57, 0xe6}},  // vxorps xmm12, xmm13, xmm14
    {Form::Three, 17, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x57, 0xc7}},  // vxorps xmm8, xmm8, xmm15
    {Form::Three, 17, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x57, 0xc9}},  // vxorps xmm1, xmm15, xmm9
    {Form::Three, 17, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x57, 0xfb}},  // vxorps xmm15, xmm11, xmm11
    {Form::Three, 18, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x54, 0xc2}},  // vandpd xmm0, xmm1, xmm2
    {Form::Three, 18, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x54, 0xdc}},  // vandpd xmm3, xmm3, xmm4
    {Form::Three, 18, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x54, 0xed}},  // vandpd xmm5, xmm6, xmm5
    {Form::Three, 18, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x54, 0xff}},  // vandpd xmm7, xmm7, xmm7
    {Form::Three, 18, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x54, 0xcb}},  // vandpd xmm9, xmm2, xmm3
    {Form::Three, 18, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x54, 0xe1}},  // vandpd xmm4, xmm10, xmm1
    {Form::Three, 18, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x54, 0xe6}},  // vandpd xmm12, xmm13, xmm14
    {Form::Three, 18, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x54, 0xc7}},  // vandpd xmm8, xmm8, xmm15
    {Form::Three, 18, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x54, 0xc9}},  // vandpd xmm1, xmm15, xmm9
    {Form::Three, 18, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x54, 0xfb}},  // vandpd xmm15, xmm11, xmm11
    {Form::Three, 19, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x14, 0xc2}},  // vunpcklps xmm0, xmm1, xmm2
    {Form::Three, 19, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x14, 0xdc}},  // vunpcklps xmm3, xmm3, xmm4
    {Form::Three, 19, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x14, 0xed}},  // vunpcklps xmm5, xmm6, xmm5
    {Form::Three, 19, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x14, 0xff}},  // vunpcklps xmm7, xmm7, xmm7
    {Form::Three, 19, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x14, 0xcb}},  // vunpcklps xmm9, xmm2, xmm3
    {Form::Three, 19, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x14, 0xe1}},  // vunpcklps xmm4, xmm10, xmm1
    {Form::Three, 19, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x14, 0xe6}},  // vunpcklps xmm12, xmm13, xmm14
    {Form::Three, 19, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x14, 0xc7}},  // vunpcklps xmm8, xmm8, xmm15
    {Form::Three, 19, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x14, 0xc9}},  // vunpcklps xmm1, xmm15, xmm9
    {Form::Three, 19, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x14, 0xfb}},  // vunpcklps xmm15, xmm11, xmm11
    {Form::Three, 19, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x14, 0xd4}},  // vunpcklps xmm2, xmm1, xmm12
    {Form::Three, 19, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x14, 0xd8}},  // vunpcklps xmm11, xmm4, xmm8
    {Form::Three, 20, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x15, 0xc2}},  // vunpckhps xmm0, xmm1, xmm2
    {Form::Three, 20, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x15, 0xdc}},  // vunpckhps xmm3, xmm3, xmm4
    {Form::Three, 20, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x15, 0xed}},  // vunpckhps xmm5, xmm6, xmm5
    {Form::Three, 20, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x15, 0xff}},  // vunpckhps xmm7, xmm7, xmm7
    {Form::Three, 20, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x15, 0xcb}},  // vunpckhps xmm9, xmm2, xmm3
    {Form::Three, 20, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x15, 0xe1}},  // vunpckhps xmm4, xmm10, xmm1
    {Form::Three, 20, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x15, 0xe6}},  // vunpckhps xmm12, xmm13, xmm14
    {Form::Three, 20, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x15, 0xc7}},  // vunpckhps xmm8, xmm8, xmm15
    {Form::Three, 20, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x15, 0xc9}},  // vunpckhps xmm1, xmm15, xmm9
    {Form::Three, 20, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x15, 0xfb}},  // vunpckhps xmm15, xmm11, xmm11
    {Form::Three, 20, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x15, 0xd4}},  // vunpckhps xmm2, xmm1, xmm12
    {Form::Three, 20, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x15, 0xd8}},  // vunpckhps xmm11, xmm4, xmm8
    {Form::Three, 21, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x14, 0xc2}},  // vunpcklpd xmm0, xmm1, xmm2
    {Form::Three, 21, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x14, 0xdc}},  // vunpcklpd xmm3, xmm3, xmm4
    {Form::Three, 21, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x14, 0xed}},  // vunpcklpd xmm5, xmm6, xmm5
    {Form::Three, 21, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x14, 0xff}},  // vunpcklpd xmm7, xmm7, xmm7
    {Form::Three, 21, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x14, 0xcb}},  // vunpcklpd xmm9, xmm2, xmm3
    {Form::Three, 21, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x14, 0xe1}},  // vunpcklpd xmm4, xmm10, xmm1
    {Form::Three, 21, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x14, 0xe6}},  // vunpcklpd xmm12, xmm13, xmm14
    {Form::Three, 21, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x14, 0xc7}},  // vunpcklpd xmm8, xmm8, xmm15
    {Form::Three, 21, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x14, 0xc9}},  // vunpcklpd xmm1, xmm15, xmm9
    {Form::Three, 21, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x14, 0xfb}},  // vunpcklpd xmm15, xmm11, xmm11
    {Form::Three, 21, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x14, 0xd4}},  // vunpcklpd xmm2, xmm1, xmm12
    {Form::Three, 21, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x14, 0xd8}},  // vunpcklpd xmm11, xmm4, xmm8
    {Form::Three, 22, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x15, 0xc2}},  // vunpckhpd xmm0, xmm1, xmm2
    {Form::Three, 22, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x15, 0xdc}},  // vunpckhpd xmm3, xmm3, xmm4
    {Form::Three, 22, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x15, 0xed}},  // vunpckhpd xmm5, xmm6, xmm5
    {Form::Three, 22, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x15, 0xff}},  // vunpckhpd xmm7, xmm7, xmm7
    {Form::Three, 22, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x15, 0xcb}},  // vunpckhpd xmm9, xmm2, xmm3
    {Form::Three, 22, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x15, 0xe1}},  // vunpckhpd xmm4, xmm10, xmm1
    {Form::Three, 22, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x15, 0xe6}},  // vunpckhpd xmm12, xmm13, xmm14
    {Form::Three, 22, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x15, 0xc7}},  // vunpckhpd xmm8, xmm8, xmm15
    {Form::Three, 22, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x15, 0xc9}},  // vunpckhpd xmm1, xmm15, xmm9
    {Form::Three, 22, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x15, 0xfb}},  // vunpckhpd xmm15, xmm11, xmm11
    {Form::Three, 22, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x15, 0xd4}},  // vunpckhpd xmm2, xmm1, xmm12
    {Form::Three, 22, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x15, 0xd8}},  // vunpckhpd xmm11, xmm4, xmm8
    {Form::Three, 23, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x12, 0xc2}},  // vmovhlps xmm0, xmm1, xmm2
    {Form::Three, 23, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x12, 0xdc}},  // vmovhlps xmm3, xmm3, xmm4
    {Form::Three, 23, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x12, 0xed}},  // vmovhlps xmm5, xmm6, xmm5
    {Form::Three, 23, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x12, 0xff}},  // vmovhlps xmm7, xmm7, xmm7
    {Form::Three, 23, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x12, 0xcb}},  // vmovhlps xmm9, xmm2, xmm3
    {Form::Three, 23, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x12, 0xe1}},  // vmovhlps xmm4, xmm10, xmm1
    {Form::Three, 23, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x12, 0xe6}},  // vmovhlps xmm12, xmm13, xmm14
    {Form::Three, 23, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x12, 0xc7}},  // vmovhlps xmm8, xmm8, xmm15
    {Form::Three, 23, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x12, 0xc9}},  // vmovhlps xmm1, xmm15, xmm9
    {Form::Three, 23, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x12, 0xfb}},  // vmovhlps xmm15, xmm11, xmm11
    {Form::Three, 23, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x12, 0xd4}},  // vmovhlps xmm2, xmm1, xmm12
    {Form::Three, 23, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x12, 0xd8}},  // vmovhlps xmm11, xmm4, xmm8
    {Form::Three, 24, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf0, 0x16, 0xc2}},  // vmovlhps xmm0, xmm1, xmm2
    {Form::Three, 24, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe0, 0x16, 0xdc}},  // vmovlhps xmm3, xmm3, xmm4
    {Form::Three, 24, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc8, 0x16, 0xed}},  // vmovlhps xmm5, xmm6, xmm5
    {Form::Three, 24, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc0, 0x16, 0xff}},  // vmovlhps xmm7, xmm7, xmm7
    {Form::Three, 24, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x68, 0x16, 0xcb}},  // vmovlhps xmm9, xmm2, xmm3
    {Form::Three, 24, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa8, 0x16, 0xe1}},  // vmovlhps xmm4, xmm10, xmm1
    {Form::Three, 24, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x10, 0x16, 0xe6}},  // vmovlhps xmm12, xmm13, xmm14
    {Form::Three, 24, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x38, 0x16, 0xc7}},  // vmovlhps xmm8, xmm8, xmm15
    {Form::Three, 24, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x00, 0x16, 0xc9}},  // vmovlhps xmm1, xmm15, xmm9
    {Form::Three, 24, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x20, 0x16, 0xfb}},  // vmovlhps xmm15, xmm11, xmm11
    {Form::Three, 24, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x70, 0x16, 0xd4}},  // vmovlhps xmm2, xmm1, xmm12
    {Form::Three, 24, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x58, 0x16, 0xd8}},  // vmovlhps xmm11, xmm4, xmm8
    {Form::Three, 25, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x6c, 0xc2}},  // vpunpcklqdq xmm0, xmm1, xmm2
    {Form::Three, 25, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x6c, 0xdc}},  // vpunpcklqdq xmm3, xmm3, xmm4
    {Form::Three, 25, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x6c, 0xed}},  // vpunpcklqdq xmm5, xmm6, xmm5
    {Form::Three, 25, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x6c, 0xff}},  // vpunpcklqdq xmm7, xmm7, xmm7
    {Form::Three, 25, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x6c, 0xcb}},  // vpunpcklqdq xmm9, xmm2, xmm3
    {Form::Three, 25, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x6c, 0xe1}},  // vpunpcklqdq xmm4, xmm10, xmm1
    {Form::Three, 25, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x6c, 0xe6}},  // vpunpcklqdq xmm12, xmm13, xmm14
    {Form::Three, 25, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x6c, 0xc7}},  // vpunpcklqdq xmm8, xmm8, xmm15
    {Form::Three, 25, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x6c, 0xc9}},  // vpunpcklqdq xmm1, xmm15, xmm9
    {Form::Three, 25, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x6c, 0xfb}},  // vpunpcklqdq xmm15, xmm11, xmm11
    {Form::Three, 25, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x6c, 0xd4}},  // vpunpcklqdq xmm2, xmm1, xmm12
    {Form::Three, 25, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x6c, 0xd8}},  // vpunpcklqdq xmm11, xmm4, xmm8
    {Form::Three, 26, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x62, 0xc2}},  // vpunpckldq xmm0, xmm1, xmm2
    {Form::Three, 26, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x62, 0xdc}},  // vpunpckldq xmm3, xmm3, xmm4
    {Form::Three, 26, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x62, 0xed}},  // vpunpckldq xmm5, xmm6, xmm5
    {Form::Three, 26, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x62, 0xff}},  // vpunpckldq xmm7, xmm7, xmm7
    {Form::Three, 26, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x62, 0xcb}},  // vpunpckldq xmm9, xmm2, xmm3
    {Form::Three, 26, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x62, 0xe1}},  // vpunpckldq xmm4, xmm10, xmm1
    {Form::Three, 26, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x62, 0xe6}},  // vpunpckldq xmm12, xmm13, xmm14
    {Form::Three, 26, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x62, 0xc7}},  // vpunpckldq xmm8, xmm8, xmm15
    {Form::Three, 26, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x62, 0xc9}},  // vpunpckldq xmm1, xmm15, xmm9
    {Form::Three, 26, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x62, 0xfb}},  // vpunpckldq xmm15, xmm11, xmm11
    {Form::Three, 26, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x62, 0xd4}},  // vpunpckldq xmm2, xmm1, xmm12
    {Form::Three, 26, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x62, 0xd8}},  // vpunpckldq xmm11, xmm4, xmm8
    {Form::Three, 27, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x61, 0xc2}},  // vpunpcklwd xmm0, xmm1, xmm2
    {Form::Three, 27, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x61, 0xdc}},  // vpunpcklwd xmm3, xmm3, xmm4
    {Form::Three, 27, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x61, 0xed}},  // vpunpcklwd xmm5, xmm6, xmm5
    {Form::Three, 27, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x61, 0xff}},  // vpunpcklwd xmm7, xmm7, xmm7
    {Form::Three, 27, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x61, 0xcb}},  // vpunpcklwd xmm9, xmm2, xmm3
    {Form::Three, 27, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x61, 0xe1}},  // vpunpcklwd xmm4, xmm10, xmm1
    {Form::Three, 27, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x61, 0xe6}},  // vpunpcklwd xmm12, xmm13, xmm14
    {Form::Three, 27, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x61, 0xc7}},  // vpunpcklwd xmm8, xmm8, xmm15
    {Form::Three, 27, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x61, 0xc9}},  // vpunpcklwd xmm1, xmm15, xmm9
    {Form::Three, 27, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x61, 0xfb}},  // vpunpcklwd xmm15, xmm11, xmm11
    {Form::Three, 27, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x61, 0xd4}},  // vpunpcklwd xmm2, xmm1, xmm12
    {Form::Three, 27, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x61, 0xd8}},  // vpunpcklwd xmm11, xmm4, xmm8
    {Form::Three, 28, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x60, 0xc2}},  // vpunpcklbw xmm0, xmm1, xmm2
    {Form::Three, 28, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x60, 0xdc}},  // vpunpcklbw xmm3, xmm3, xmm4
    {Form::Three, 28, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x60, 0xed}},  // vpunpcklbw xmm5, xmm6, xmm5
    {Form::Three, 28, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x60, 0xff}},  // vpunpcklbw xmm7, xmm7, xmm7
    {Form::Three, 28, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x60, 0xcb}},  // vpunpcklbw xmm9, xmm2, xmm3
    {Form::Three, 28, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x60, 0xe1}},  // vpunpcklbw xmm4, xmm10, xmm1
    {Form::Three, 28, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x60, 0xe6}},  // vpunpcklbw xmm12, xmm13, xmm14
    {Form::Three, 28, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x60, 0xc7}},  // vpunpcklbw xmm8, xmm8, xmm15
    {Form::Three, 28, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x60, 0xc9}},  // vpunpcklbw xmm1, xmm15, xmm9
    {Form::Three, 28, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x60, 0xfb}},  // vpunpcklbw xmm15, xmm11, xmm11
    {Form::Three, 28, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x60, 0xd4}},  // vpunpcklbw xmm2, xmm1, xmm12
    {Form::Three, 28, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x60, 0xd8}},  // vpunpcklbw xmm11, xmm4, xmm8
    {Form::Three, 29, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x6b, 0xc2}},  // vpackssdw xmm0, xmm1, xmm2
    {Form::Three, 29, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x6b, 0xdc}},  // vpackssdw xmm3, xmm3, xmm4
    {Form::Three, 29, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x6b, 0xed}},  // vpackssdw xmm5, xmm6, xmm5
    {Form::Three, 29, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x6b, 0xff}},  // vpackssdw xmm7, xmm7, xmm7
    {Form::Three, 29, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x6b, 0xcb}},  // vpackssdw xmm9, xmm2, xmm3
    {Form::Three, 29, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x6b, 0xe1}},  // vpackssdw xmm4, xmm10, xmm1
    {Form::Three, 29, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x6b, 0xe6}},  // vpackssdw xmm12, xmm13, xmm14
    {Form::Three, 29, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x6b, 0xc7}},  // vpackssdw xmm8, xmm8, xmm15
    {Form::Three, 29, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x6b, 0xc9}},  // vpackssdw xmm1, xmm15, xmm9
    {Form::Three, 29, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x6b, 0xfb}},  // vpackssdw xmm15, xmm11, xmm11
    {Form::Three, 29, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x6b, 0xd4}},  // vpackssdw xmm2, xmm1, xmm12
    {Form::Three, 29, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x6b, 0xd8}},  // vpackssdw xmm11, xmm4, xmm8
    {Form::Three, 30, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x63, 0xc2}},  // vpacksswb xmm0, xmm1, xmm2
    {Form::Three, 30, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x63, 0xdc}},  // vpacksswb xmm3, xmm3, xmm4
    {Form::Three, 30, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x63, 0xed}},  // vpacksswb xmm5, xmm6, xmm5
    {Form::Three, 30, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x63, 0xff}},  // vpacksswb xmm7, xmm7, xmm7
    {Form::Three, 30, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x63, 0xcb}},  // vpacksswb xmm9, xmm2, xmm3
    {Form::Three, 30, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x63, 0xe1}},  // vpacksswb xmm4, xmm10, xmm1
    {Form::Three, 30, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x63, 0xe6}},  // vpacksswb xmm12, xmm13, xmm14
    {Form::Three, 30, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x63, 0xc7}},  // vpacksswb xmm8, xmm8, xmm15
    {Form::Three, 30, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x63, 0xc9}},  // vpacksswb xmm1, xmm15, xmm9
    {Form::Three, 30, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x63, 0xfb}},  // vpacksswb xmm15, xmm11, xmm11
    {Form::Three, 30, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x63, 0xd4}},  // vpacksswb xmm2, xmm1, xmm12
    {Form::Three, 30, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x63, 0xd8}},  // vpacksswb xmm11, xmm4, xmm8
    {Form::Three, 31, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x66, 0xc2}},  // vpcmpgtd xmm0, xmm1, xmm2
    {Form::Three, 31, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0x66, 0xdc}},  // vpcmpgtd xmm3, xmm3, xmm4
    {Form::Three, 31, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0x66, 0xed}},  // vpcmpgtd xmm5, xmm6, xmm5
    {Form::Three, 31, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x66, 0xff}},  // vpcmpgtd xmm7, xmm7, xmm7
    {Form::Three, 31, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x66, 0xcb}},  // vpcmpgtd xmm9, xmm2, xmm3
    {Form::Three, 31, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x66, 0xe1}},  // vpcmpgtd xmm4, xmm10, xmm1
    {Form::Three, 31, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0x66, 0xe6}},  // vpcmpgtd xmm12, xmm13, xmm14
    {Form::Three, 31, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0x66, 0xc7}},  // vpcmpgtd xmm8, xmm8, xmm15
    {Form::Three, 31, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0x66, 0xc9}},  // vpcmpgtd xmm1, xmm15, xmm9
    {Form::Three, 31, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0x66, 0xfb}},  // vpcmpgtd xmm15, xmm11, xmm11
    {Form::Three, 31, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0x66, 0xd4}},  // vpcmpgtd xmm2, xmm1, xmm12
    {Form::Three, 31, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0x66, 0xd8}},  // vpcmpgtd xmm11, xmm4, xmm8
    {Form::Three, 32, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0xdb, 0xc2}},  // vpand xmm0, xmm1, xmm2
    {Form::Three, 32, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0xdb, 0xdc}},  // vpand xmm3, xmm3, xmm4
    {Form::Three, 32, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0xdb, 0xed}},  // vpand xmm5, xmm6, xmm5
    {Form::Three, 32, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0xdb, 0xff}},  // vpand xmm7, xmm7, xmm7
    {Form::Three, 32, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0xdb, 0xcb}},  // vpand xmm9, xmm2, xmm3
    {Form::Three, 32, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0xdb, 0xe1}},  // vpand xmm4, xmm10, xmm1
    {Form::Three, 32, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0xdb, 0xe6}},  // vpand xmm12, xmm13, xmm14
    {Form::Three, 32, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0xdb, 0xc7}},  // vpand xmm8, xmm8, xmm15
    {Form::Three, 32, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0xdb, 0xc9}},  // vpand xmm1, xmm15, xmm9
    {Form::Three, 32, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0xdb, 0xfb}},  // vpand xmm15, xmm11, xmm11
    {Form::Three, 33, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0xdf, 0xc2}},  // vpandn xmm0, xmm1, xmm2
    {Form::Three, 33, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0xdf, 0xdc}},  // vpandn xmm3, xmm3, xmm4
    {Form::Three, 33, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0xdf, 0xed}},  // vpandn xmm5, xmm6, xmm5
    {Form::Three, 33, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0xdf, 0xff}},  // vpandn xmm7, xmm7, xmm7
    {Form::Three, 33, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0xdf, 0xcb}},  // vpandn xmm9, xmm2, xmm3
    {Form::Three, 33, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0xdf, 0xe1}},  // vpandn xmm4, xmm10, xmm1
    {Form::Three, 33, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0xdf, 0xe6}},  // vpandn xmm12, xmm13, xmm14
    {Form::Three, 33, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0xdf, 0xc7}},  // vpandn xmm8, xmm8, xmm15
    {Form::Three, 33, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0xdf, 0xc9}},  // vpandn xmm1, xmm15, xmm9
    {Form::Three, 33, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0xdf, 0xfb}},  // vpandn xmm15, xmm11, xmm11
    {Form::Three, 33, 2, 12, 255, 255, 1, 0, 1, 5, {0xc4, 0xc1, 0x71, 0xdf, 0xd4}},  // vpandn xmm2, xmm1, xmm12
    {Form::Three, 33, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x59, 0xdf, 0xd8}},  // vpandn xmm11, xmm4, xmm8
    {Form::Three, 34, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0xeb, 0xc2}},  // vpor xmm0, xmm1, xmm2
    {Form::Three, 34, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe1, 0xeb, 0xdc}},  // vpor xmm3, xmm3, xmm4
    {Form::Three, 34, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xc9, 0xeb, 0xed}},  // vpor xmm5, xmm6, xmm5
    {Form::Three, 34, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0xeb, 0xff}},  // vpor xmm7, xmm7, xmm7
    {Form::Three, 34, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x69, 0xeb, 0xcb}},  // vpor xmm9, xmm2, xmm3
    {Form::Three, 34, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0xeb, 0xe1}},  // vpor xmm4, xmm10, xmm1
    {Form::Three, 34, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x11, 0xeb, 0xe6}},  // vpor xmm12, xmm13, xmm14
    {Form::Three, 34, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x39, 0xeb, 0xc7}},  // vpor xmm8, xmm8, xmm15
    {Form::Three, 34, 1, 9, 255, 255, 1, 0, 15, 5, {0xc4, 0xc1, 0x01, 0xeb, 0xc9}},  // vpor xmm1, xmm15, xmm9
    {Form::Three, 34, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x21, 0xeb, 0xfb}},  // vpor xmm15, xmm11, xmm11
    {Form::Three, 35, 0, 2, 255, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x10, 0xc2}},  // vmovsd xmm0, xmm1, xmm2
    {Form::Three, 35, 3, 4, 255, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x10, 0xdc}},  // vmovsd xmm3, xmm3, xmm4
    {Form::Three, 35, 5, 5, 255, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x10, 0xed}},  // vmovsd xmm5, xmm6, xmm5
    {Form::Three, 35, 7, 7, 255, 255, 1, 0, 7, 4, {0xc5, 0xc3, 0x10, 0xff}},  // vmovsd xmm7, xmm7, xmm7
    {Form::Three, 35, 9, 3, 255, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x10, 0xcb}},  // vmovsd xmm9, xmm2, xmm3
    {Form::Three, 35, 4, 1, 255, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x10, 0xe1}},  // vmovsd xmm4, xmm10, xmm1
    {Form::Three, 35, 12, 14, 255, 255, 1, 0, 13, 5, {0xc4, 0x41, 0x13, 0x10, 0xe6}},  // vmovsd xmm12, xmm13, xmm14
    {Form::Three, 35, 8, 15, 255, 255, 1, 0, 8, 5, {0xc4, 0x41, 0x3b, 0x10, 0xc7}},  // vmovsd xmm8, xmm8, xmm15
    {Form::Three, 35, 15, 11, 255, 255, 1, 0, 11, 5, {0xc4, 0x41, 0x23, 0x10, 0xfb}},  // vmovsd xmm15, xmm11, xmm11
    {Form::Three, 35, 11, 8, 255, 255, 1, 0, 4, 5, {0xc4, 0x41, 0x5b, 0x10, 0xd8}},  // vmovsd xmm11, xmm4, xmm8
    {Form::Three, 36, 0, 2, 255, 255, 1, 0, 1, 5, {0xc5, 0xf0, 0xc6, 0xc2, 0x01}},  // vshufps xmm0, xmm1, xmm2, 1
    {Form::Three, 36, 3, 4, 255, 255, 1, 0, 3, 5, {0xc5, 0xe0, 0xc6, 0xdc, 0x01}},  // vshufps xmm3, xmm3, xmm4, 1
    {Form::Three, 36, 5, 5, 255, 255, 1, 0, 6, 5, {0xc5, 0xc8, 0xc6, 0xed, 0x01}},  // vshufps xmm5, xmm6, xmm5, 1
    {Form::Three, 36, 7, 7, 255, 255, 1, 0, 7, 5, {0xc5, 0xc0, 0xc6, 0xff, 0x01}},  // vshufps xmm7, xmm7, xmm7, 1
    {Form::Three, 36, 9, 3, 255, 255, 1, 0, 2, 5, {0xc5, 0x68, 0xc6, 0xcb, 0x01}},  // vshufps xmm9, xmm2, xmm3, 1
    {Form::Three, 36, 4, 1, 255, 255, 1, 0, 10, 5, {0xc5, 0xa8, 0xc6, 0xe1, 0x01}},  // vshufps xmm4, xmm10, xmm1, 1
    {Form::Three, 36, 12, 14, 255, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x10, 0xc6, 0xe6, 0x01}},  // vshufps xmm12, xmm13, xmm14, 1
    {Form::Three, 36, 8, 15, 255, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x38, 0xc6, 0xc7, 0x01}},  // vshufps xmm8, xmm8, xmm15, 1
    {Form::Three, 36, 1, 9, 255, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x00, 0xc6, 0xc9, 0x01}},  // vshufps xmm1, xmm15, xmm9, 1
    {Form::Three, 36, 15, 11, 255, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x20, 0xc6, 0xfb, 0x01}},  // vshufps xmm15, xmm11, xmm11, 1
    {Form::Three, 36, 2, 12, 255, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x70, 0xc6, 0xd4, 0x01}},  // vshufps xmm2, xmm1, xmm12, 1
    {Form::Three, 36, 11, 8, 255, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x58, 0xc6, 0xd8, 0x01}},  // vshufps xmm11, xmm4, xmm8, 1
    {Form::Three, 37, 0, 2, 255, 255, 1, 0, 1, 5, {0xc5, 0xf1, 0xc6, 0xc2, 0x01}},  // vshufpd xmm0, xmm1, xmm2, 1
    {Form::Three, 37, 3, 4, 255, 255, 1, 0, 3, 5, {0xc5, 0xe1, 0xc6, 0xdc, 0x01}},  // vshufpd xmm3, xmm3, xmm4, 1
    {Form::Three, 37, 5, 5, 255, 255, 1, 0, 6, 5, {0xc5, 0xc9, 0xc6, 0xed, 0x01}},  // vshufpd xmm5, xmm6, xmm5, 1
    {Form::Three, 37, 7, 7, 255, 255, 1, 0, 7, 5, {0xc5, 0xc1, 0xc6, 0xff, 0x01}},  // vshufpd xmm7, xmm7, xmm7, 1
    {Form::Three, 37, 9, 3, 255, 255, 1, 0, 2, 5, {0xc5, 0x69, 0xc6, 0xcb, 0x01}},  // vshufpd xmm9, xmm2, xmm3, 1
    {Form::Three, 37, 4, 1, 255, 255, 1, 0, 10, 5, {0xc5, 0xa9, 0xc6, 0xe1, 0x01}},  // vshufpd xmm4, xmm10, xmm1, 1
    {Form::Three, 37, 12, 14, 255, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x11, 0xc6, 0xe6, 0x01}},  // vshufpd xmm12, xmm13, xmm14, 1
    {Form::Three, 37, 8, 15, 255, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x39, 0xc6, 0xc7, 0x01}},  // vshufpd xmm8, xmm8, xmm15, 1
    {Form::Three, 37, 1, 9, 255, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x01, 0xc6, 0xc9, 0x01}},  // vshufpd xmm1, xmm15, xmm9, 1
    {Form::Three, 37, 15, 11, 255, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x21, 0xc6, 0xfb, 0x01}},  // vshufpd xmm15, xmm11, xmm11, 1
    {Form::Three, 37, 2, 12, 255, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x71, 0xc6, 0xd4, 0x01}},  // vshufpd xmm2, xmm1, xmm12, 1
    {Form::Three, 37, 11, 8, 255, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x59, 0xc6, 0xd8, 0x01}},  // vshufpd xmm11, xmm4, xmm8, 1
    {Form::Three, 38, 0, 2, 255, 255, 1, 0, 1, 5, {0xc5, 0xf0, 0xc2, 0xc2, 0x01}},  // vcmpps xmm0, xmm1, xmm2, 1
    {Form::Three, 38, 3, 4, 255, 255, 1, 0, 3, 5, {0xc5, 0xe0, 0xc2, 0xdc, 0x01}},  // vcmpps xmm3, xmm3, xmm4, 1
    {Form::Three, 38, 5, 5, 255, 255, 1, 0, 6, 5, {0xc5, 0xc8, 0xc2, 0xed, 0x01}},  // vcmpps xmm5, xmm6, xmm5, 1
    {Form::Three, 38, 7, 7, 255, 255, 1, 0, 7, 5, {0xc5, 0xc0, 0xc2, 0xff, 0x01}},  // vcmpps xmm7, xmm7, xmm7, 1
    {Form::Three, 38, 9, 3, 255, 255, 1, 0, 2, 5, {0xc5, 0x68, 0xc2, 0xcb, 0x01}},  // vcmpps xmm9, xmm2, xmm3, 1
    {Form::Three, 38, 4, 1, 255, 255, 1, 0, 10, 5, {0xc5, 0xa8, 0xc2, 0xe1, 0x01}},  // vcmpps xmm4, xmm10, xmm1, 1
    {Form::Three, 38, 12, 14, 255, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x10, 0xc2, 0xe6, 0x01}},  // vcmpps xmm12, xmm13, xmm14, 1
    {Form::Three, 38, 8, 15, 255, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x38, 0xc2, 0xc7, 0x01}},  // vcmpps xmm8, xmm8, xmm15, 1
    {Form::Three, 38, 1, 9, 255, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x00, 0xc2, 0xc9, 0x01}},  // vcmpps xmm1, xmm15, xmm9, 1
    {Form::Three, 38, 15, 11, 255, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x20, 0xc2, 0xfb, 0x01}},  // vcmpps xmm15, xmm11, xmm11, 1
    {Form::Three, 38, 2, 12, 255, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x70, 0xc2, 0xd4, 0x01}},  // vcmpps xmm2, xmm1, xmm12, 1
    {Form::Three, 38, 11, 8, 255, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x58, 0xc2, 0xd8, 0x01}},  // vcmpps xmm11, xmm4, xmm8, 1
    {Form::Three, 39, 0, 2, 255, 255, 1, 0, 1, 5, {0xc5, 0xf1, 0xc2, 0xc2, 0x01}},  // vcmppd xmm0, xmm1, xmm2, 1
    {Form::Three, 39, 3, 4, 255, 255, 1, 0, 3, 5, {0xc5, 0xe1, 0xc2, 0xdc, 0x01}},  // vcmppd xmm3, xmm3, xmm4, 1
    {Form::Three, 39, 5, 5, 255, 255, 1, 0, 6, 5, {0xc5, 0xc9, 0xc2, 0xed, 0x01}},  // vcmppd xmm5, xmm6, xmm5, 1
    {Form::Three, 39, 7, 7, 255, 255, 1, 0, 7, 5, {0xc5, 0xc1, 0xc2, 0xff, 0x01}},  // vcmppd xmm7, xmm7, xmm7, 1
    {Form::Three, 39, 9, 3, 255, 255, 1, 0, 2, 5, {0xc5, 0x69, 0xc2, 0xcb, 0x01}},  // vcmppd xmm9, xmm2, xmm3, 1
    {Form::Three, 39, 4, 1, 255, 255, 1, 0, 10, 5, {0xc5, 0xa9, 0xc2, 0xe1, 0x01}},  // vcmppd xmm4, xmm10, xmm1, 1
    {Form::Three, 39, 12, 14, 255, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x11, 0xc2, 0xe6, 0x01}},  // vcmppd xmm12, xmm13, xmm14, 1
    {Form::Three, 39, 8, 15, 255, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x39, 0xc2, 0xc7, 0x01}},  // vcmppd xmm8, xmm8, xmm15, 1
    {Form::Three, 39, 1, 9, 255, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x01, 0xc2, 0xc9, 0x01}},  // vcmppd xmm1, xmm15, xmm9, 1
    {Form::Three, 39, 15, 11, 255, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x21, 0xc2, 0xfb, 0x01}},  // vcmppd xmm15, xmm11, xmm11, 1
    {Form::Three, 39, 2, 12, 255, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x71, 0xc2, 0xd4, 0x01}},  // vcmppd xmm2, xmm1, xmm12, 1
    {Form::Three, 39, 11, 8, 255, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x59, 0xc2, 0xd8, 0x01}},  // vcmppd xmm11, xmm4, xmm8, 1
    {Form::Three, 40, 0, 2, 255, 255, 1, 0, 1, 5, {0xc5, 0xf3, 0xc2, 0xc2, 0x01}},  // vcmpsd xmm0, xmm1, xmm2, 1
    {Form::Three, 40, 3, 4, 255, 255, 1, 0, 3, 5, {0xc5, 0xe3, 0xc2, 0xdc, 0x01}},  // vcmpsd xmm3, xmm3, xmm4, 1
    {Form::Three, 40, 5, 5, 255, 255, 1, 0, 6, 5, {0xc5, 0xcb, 0xc2, 0xed, 0x01}},  // vcmpsd xmm5, xmm6, xmm5, 1
    {Form::Three, 40, 7, 7, 255, 255, 1, 0, 7, 5, {0xc5, 0xc3, 0xc2, 0xff, 0x01}},  // vcmpsd xmm7, xmm7, xmm7, 1
    {Form::Three, 40, 9, 3, 255, 255, 1, 0, 2, 5, {0xc5, 0x6b, 0xc2, 0xcb, 0x01}},  // vcmpsd xmm9, xmm2, xmm3, 1
    {Form::Three, 40, 4, 1, 255, 255, 1, 0, 10, 5, {0xc5, 0xab, 0xc2, 0xe1, 0x01}},  // vcmpsd xmm4, xmm10, xmm1, 1
    {Form::Three, 40, 12, 14, 255, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x13, 0xc2, 0xe6, 0x01}},  // vcmpsd xmm12, xmm13, xmm14, 1
    {Form::Three, 40, 8, 15, 255, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x3b, 0xc2, 0xc7, 0x01}},  // vcmpsd xmm8, xmm8, xmm15, 1
    {Form::Three, 40, 1, 9, 255, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x03, 0xc2, 0xc9, 0x01}},  // vcmpsd xmm1, xmm15, xmm9, 1
    {Form::Three, 40, 15, 11, 255, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x23, 0xc2, 0xfb, 0x01}},  // vcmpsd xmm15, xmm11, xmm11, 1
    {Form::Three, 40, 2, 12, 255, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x73, 0xc2, 0xd4, 0x01}},  // vcmpsd xmm2, xmm1, xmm12, 1
    {Form::Three, 40, 11, 8, 255, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x5b, 0xc2, 0xd8, 0x01}},  // vcmpsd xmm11, xmm4, xmm8, 1
    {Form::ThreeLoad, 0, 0, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x43, 0x08}},  // vaddsd xmm0, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 1, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x4b, 0x08}},  // vaddsd xmm1, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 2, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x53, 0x08}},  // vaddsd xmm2, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 3, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x5b, 0x08}},  // vaddsd xmm3, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 4, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x63, 0x08}},  // vaddsd xmm4, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 5, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x6b, 0x08}},  // vaddsd xmm5, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 6, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x73, 0x08}},  // vaddsd xmm6, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 7, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xfb, 0x58, 0x7b, 0x08}},  // vaddsd xmm7, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 8, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x43, 0x08}},  // vaddsd xmm8, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 9, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x4b, 0x08}},  // vaddsd xmm9, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 10, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x53, 0x08}},  // vaddsd xmm10, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 11, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x5b, 0x08}},  // vaddsd xmm11, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 12, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x63, 0x08}},  // vaddsd xmm12, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 13, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x6b, 0x08}},  // vaddsd xmm13, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 14, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x73, 0x08}},  // vaddsd xmm14, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 15, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x7b, 0x58, 0x7b, 0x08}},  // vaddsd xmm15, xmm0, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 2, 0, 0, 255, 1, 0, 0, 4, {0xc5, 0xfb, 0x58, 0x10}},  // vaddsd xmm2, xmm0, qword ptr [rax]
    {Form::ThreeLoad, 0, 2, 0, 4, 255, 1, 8, 0, 6, {0xc5, 0xfb, 0x58, 0x54, 0x24, 0x08}},  // vaddsd xmm2, xmm0, qword ptr [rsp + 8]
    {Form::ThreeLoad, 0, 2, 0, 13, 255, 1, 0, 0, 6, {0xc4, 0xc1, 0x7b, 0x58, 0x55, 0x00}},  // vaddsd xmm2, xmm0, qword ptr [r13]
    {Form::ThreeLoad, 0, 2, 0, 12, 9, 8, -4096, 0, 10, {0xc4, 0x81, 0x7b, 0x58, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vaddsd xmm2, xmm0, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 0, 2, 0, 5, 255, 1, 74565, 0, 8, {0xc5, 0xfb, 0x58, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vaddsd xmm2, xmm0, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 0, 9, 0, 0, 255, 1, 0, 0, 4, {0xc5, 0x7b, 0x58, 0x08}},  // vaddsd xmm9, xmm0, qword ptr [rax]
    {Form::ThreeLoad, 0, 9, 0, 4, 255, 1, 8, 0, 6, {0xc5, 0x7b, 0x58, 0x4c, 0x24, 0x08}},  // vaddsd xmm9, xmm0, qword ptr [rsp + 8]
    {Form::ThreeLoad, 0, 9, 0, 13, 255, 1, 0, 0, 6, {0xc4, 0x41, 0x7b, 0x58, 0x4d, 0x00}},  // vaddsd xmm9, xmm0, qword ptr [r13]
    {Form::ThreeLoad, 0, 9, 0, 12, 9, 8, -4096, 0, 10, {0xc4, 0x01, 0x7b, 0x58, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vaddsd xmm9, xmm0, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 0, 9, 0, 5, 255, 1, 74565, 0, 8, {0xc5, 0x7b, 0x58, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vaddsd xmm9, xmm0, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 0, 0, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x43, 0x08}},  // vaddsd xmm0, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 1, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x4b, 0x08}},  // vaddsd xmm1, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 2, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x53, 0x08}},  // vaddsd xmm2, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 3, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x5b, 0x08}},  // vaddsd xmm3, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 4, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x63, 0x08}},  // vaddsd xmm4, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 5, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x6b, 0x08}},  // vaddsd xmm5, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 6, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x73, 0x08}},  // vaddsd xmm6, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 7, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xbb, 0x58, 0x7b, 0x08}},  // vaddsd xmm7, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 8, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x43, 0x08}},  // vaddsd xmm8, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 9, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x4b, 0x08}},  // vaddsd xmm9, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 10, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x53, 0x08}},  // vaddsd xmm10, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 11, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x5b, 0x08}},  // vaddsd xmm11, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 12, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x63, 0x08}},  // vaddsd xmm12, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 13, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x6b, 0x08}},  // vaddsd xmm13, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 14, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x73, 0x08}},  // vaddsd xmm14, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 15, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x3b, 0x58, 0x7b, 0x08}},  // vaddsd xmm15, xmm8, qword ptr [rbx + 8]
    {Form::ThreeLoad, 0, 2, 0, 0, 255, 1, 0, 8, 4, {0xc5, 0xbb, 0x58, 0x10}},  // vaddsd xmm2, xmm8, qword ptr [rax]
    {Form::ThreeLoad, 0, 2, 0, 4, 255, 1, 8, 8, 6, {0xc5, 0xbb, 0x58, 0x54, 0x24, 0x08}},  // vaddsd xmm2, xmm8, qword ptr [rsp + 8]
    {Form::ThreeLoad, 0, 2, 0, 13, 255, 1, 0, 8, 6, {0xc4, 0xc1, 0x3b, 0x58, 0x55, 0x00}},  // vaddsd xmm2, xmm8, qword ptr [r13]
    {Form::ThreeLoad, 0, 2, 0, 12, 9, 8, -4096, 8, 10, {0xc4, 0x81, 0x3b, 0x58, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vaddsd xmm2, xmm8, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 0, 2, 0, 5, 255, 1, 74565, 8, 8, {0xc5, 0xbb, 0x58, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vaddsd xmm2, xmm8, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 0, 9, 0, 0, 255, 1, 0, 8, 4, {0xc5, 0x3b, 0x58, 0x08}},  // vaddsd xmm9, xmm8, qword ptr [rax]
    {Form::ThreeLoad, 0, 9, 0, 4, 255, 1, 8, 8, 6, {0xc5, 0x3b, 0x58, 0x4c, 0x24, 0x08}},  // vaddsd xmm9, xmm8, qword ptr [rsp + 8]
    {Form::ThreeLoad, 0, 9, 0, 13, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x3b, 0x58, 0x4d, 0x00}},  // vaddsd xmm9, xmm8, qword ptr [r13]
    {Form::ThreeLoad, 0, 9, 0, 12, 9, 8, -4096, 8, 10, {0xc4, 0x01, 0x3b, 0x58, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vaddsd xmm9, xmm8, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 0, 9, 0, 5, 255, 1, 74565, 8, 8, {0xc5, 0x3b, 0x58, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vaddsd xmm9, xmm8, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 1, 0, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x43, 0x08}},  // vsubsd xmm0, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 1, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x4b, 0x08}},  // vsubsd xmm1, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 2, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x53, 0x08}},  // vsubsd xmm2, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 3, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x5b, 0x08}},  // vsubsd xmm3, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 4, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x63, 0x08}},  // vsubsd xmm4, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 5, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x6b, 0x08}},  // vsubsd xmm5, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 6, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x73, 0x08}},  // vsubsd xmm6, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 7, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf3, 0x5c, 0x7b, 0x08}},  // vsubsd xmm7, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 8, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x43, 0x08}},  // vsubsd xmm8, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 9, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x4b, 0x08}},  // vsubsd xmm9, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 10, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x53, 0x08}},  // vsubsd xmm10, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 11, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x5b, 0x08}},  // vsubsd xmm11, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 12, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x63, 0x08}},  // vsubsd xmm12, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 13, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x6b, 0x08}},  // vsubsd xmm13, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 14, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x73, 0x08}},  // vsubsd xmm14, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 15, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x73, 0x5c, 0x7b, 0x08}},  // vsubsd xmm15, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 2, 0, 0, 255, 1, 0, 1, 4, {0xc5, 0xf3, 0x5c, 0x10}},  // vsubsd xmm2, xmm1, qword ptr [rax]
    {Form::ThreeLoad, 1, 2, 0, 4, 255, 1, 8, 1, 6, {0xc5, 0xf3, 0x5c, 0x54, 0x24, 0x08}},  // vsubsd xmm2, xmm1, qword ptr [rsp + 8]
    {Form::ThreeLoad, 1, 2, 0, 13, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x73, 0x5c, 0x55, 0x00}},  // vsubsd xmm2, xmm1, qword ptr [r13]
    {Form::ThreeLoad, 1, 2, 0, 12, 9, 8, -4096, 1, 10, {0xc4, 0x81, 0x73, 0x5c, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsubsd xmm2, xmm1, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 1, 2, 0, 5, 255, 1, 74565, 1, 8, {0xc5, 0xf3, 0x5c, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vsubsd xmm2, xmm1, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 1, 9, 0, 0, 255, 1, 0, 1, 4, {0xc5, 0x73, 0x5c, 0x08}},  // vsubsd xmm9, xmm1, qword ptr [rax]
    {Form::ThreeLoad, 1, 9, 0, 4, 255, 1, 8, 1, 6, {0xc5, 0x73, 0x5c, 0x4c, 0x24, 0x08}},  // vsubsd xmm9, xmm1, qword ptr [rsp + 8]
    {Form::ThreeLoad, 1, 9, 0, 13, 255, 1, 0, 1, 6, {0xc4, 0x41, 0x73, 0x5c, 0x4d, 0x00}},  // vsubsd xmm9, xmm1, qword ptr [r13]
    {Form::ThreeLoad, 1, 9, 0, 12, 9, 8, -4096, 1, 10, {0xc4, 0x01, 0x73, 0x5c, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsubsd xmm9, xmm1, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 1, 9, 0, 5, 255, 1, 74565, 1, 8, {0xc5, 0x73, 0x5c, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vsubsd xmm9, xmm1, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 1, 0, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x43, 0x08}},  // vsubsd xmm0, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 1, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x4b, 0x08}},  // vsubsd xmm1, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 2, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x53, 0x08}},  // vsubsd xmm2, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 3, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x5b, 0x08}},  // vsubsd xmm3, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 4, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x63, 0x08}},  // vsubsd xmm4, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 5, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x6b, 0x08}},  // vsubsd xmm5, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 6, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x73, 0x08}},  // vsubsd xmm6, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 7, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb3, 0x5c, 0x7b, 0x08}},  // vsubsd xmm7, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 8, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x43, 0x08}},  // vsubsd xmm8, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 9, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x4b, 0x08}},  // vsubsd xmm9, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 10, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x53, 0x08}},  // vsubsd xmm10, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 11, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x5b, 0x08}},  // vsubsd xmm11, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 12, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x63, 0x08}},  // vsubsd xmm12, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 13, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x6b, 0x08}},  // vsubsd xmm13, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 14, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x73, 0x08}},  // vsubsd xmm14, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 15, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x33, 0x5c, 0x7b, 0x08}},  // vsubsd xmm15, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 1, 2, 0, 0, 255, 1, 0, 9, 4, {0xc5, 0xb3, 0x5c, 0x10}},  // vsubsd xmm2, xmm9, qword ptr [rax]
    {Form::ThreeLoad, 1, 2, 0, 4, 255, 1, 8, 9, 6, {0xc5, 0xb3, 0x5c, 0x54, 0x24, 0x08}},  // vsubsd xmm2, xmm9, qword ptr [rsp + 8]
    {Form::ThreeLoad, 1, 2, 0, 13, 255, 1, 0, 9, 6, {0xc4, 0xc1, 0x33, 0x5c, 0x55, 0x00}},  // vsubsd xmm2, xmm9, qword ptr [r13]
    {Form::ThreeLoad, 1, 2, 0, 12, 9, 8, -4096, 9, 10, {0xc4, 0x81, 0x33, 0x5c, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsubsd xmm2, xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 1, 2, 0, 5, 255, 1, 74565, 9, 8, {0xc5, 0xb3, 0x5c, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vsubsd xmm2, xmm9, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 1, 9, 0, 0, 255, 1, 0, 9, 4, {0xc5, 0x33, 0x5c, 0x08}},  // vsubsd xmm9, xmm9, qword ptr [rax]
    {Form::ThreeLoad, 1, 9, 0, 4, 255, 1, 8, 9, 6, {0xc5, 0x33, 0x5c, 0x4c, 0x24, 0x08}},  // vsubsd xmm9, xmm9, qword ptr [rsp + 8]
    {Form::ThreeLoad, 1, 9, 0, 13, 255, 1, 0, 9, 6, {0xc4, 0x41, 0x33, 0x5c, 0x4d, 0x00}},  // vsubsd xmm9, xmm9, qword ptr [r13]
    {Form::ThreeLoad, 1, 9, 0, 12, 9, 8, -4096, 9, 10, {0xc4, 0x01, 0x33, 0x5c, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsubsd xmm9, xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 1, 9, 0, 5, 255, 1, 74565, 9, 8, {0xc5, 0x33, 0x5c, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vsubsd xmm9, xmm9, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 2, 0, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x43, 0x08}},  // vmulsd xmm0, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 1, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x4b, 0x08}},  // vmulsd xmm1, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 2, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x53, 0x08}},  // vmulsd xmm2, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 3, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x5b, 0x08}},  // vmulsd xmm3, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 4, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x63, 0x08}},  // vmulsd xmm4, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 5, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x6b, 0x08}},  // vmulsd xmm5, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 6, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x73, 0x08}},  // vmulsd xmm6, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 7, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xeb, 0x59, 0x7b, 0x08}},  // vmulsd xmm7, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 8, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x43, 0x08}},  // vmulsd xmm8, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 9, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x4b, 0x08}},  // vmulsd xmm9, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 10, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x53, 0x08}},  // vmulsd xmm10, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 11, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x5b, 0x08}},  // vmulsd xmm11, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 12, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x63, 0x08}},  // vmulsd xmm12, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 13, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x6b, 0x08}},  // vmulsd xmm13, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 14, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x73, 0x08}},  // vmulsd xmm14, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 15, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x6b, 0x59, 0x7b, 0x08}},  // vmulsd xmm15, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 2, 0, 0, 255, 1, 0, 2, 4, {0xc5, 0xeb, 0x59, 0x10}},  // vmulsd xmm2, xmm2, qword ptr [rax]
    {Form::ThreeLoad, 2, 2, 0, 4, 255, 1, 8, 2, 6, {0xc5, 0xeb, 0x59, 0x54, 0x24, 0x08}},  // vmulsd xmm2, xmm2, qword ptr [rsp + 8]
    {Form::ThreeLoad, 2, 2, 0, 13, 255, 1, 0, 2, 6, {0xc4, 0xc1, 0x6b, 0x59, 0x55, 0x00}},  // vmulsd xmm2, xmm2, qword ptr [r13]
    {Form::ThreeLoad, 2, 2, 0, 12, 9, 8, -4096, 2, 10, {0xc4, 0x81, 0x6b, 0x59, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmulsd xmm2, xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 2, 2, 0, 5, 255, 1, 74565, 2, 8, {0xc5, 0xeb, 0x59, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmulsd xmm2, xmm2, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 2, 9, 0, 0, 255, 1, 0, 2, 4, {0xc5, 0x6b, 0x59, 0x08}},  // vmulsd xmm9, xmm2, qword ptr [rax]
    {Form::ThreeLoad, 2, 9, 0, 4, 255, 1, 8, 2, 6, {0xc5, 0x6b, 0x59, 0x4c, 0x24, 0x08}},  // vmulsd xmm9, xmm2, qword ptr [rsp + 8]
    {Form::ThreeLoad, 2, 9, 0, 13, 255, 1, 0, 2, 6, {0xc4, 0x41, 0x6b, 0x59, 0x4d, 0x00}},  // vmulsd xmm9, xmm2, qword ptr [r13]
    {Form::ThreeLoad, 2, 9, 0, 12, 9, 8, -4096, 2, 10, {0xc4, 0x01, 0x6b, 0x59, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmulsd xmm9, xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 2, 9, 0, 5, 255, 1, 74565, 2, 8, {0xc5, 0x6b, 0x59, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmulsd xmm9, xmm2, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 2, 0, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x43, 0x08}},  // vmulsd xmm0, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 1, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x4b, 0x08}},  // vmulsd xmm1, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 2, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x53, 0x08}},  // vmulsd xmm2, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 3, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x5b, 0x08}},  // vmulsd xmm3, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 4, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x63, 0x08}},  // vmulsd xmm4, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 5, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x6b, 0x08}},  // vmulsd xmm5, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 6, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x73, 0x08}},  // vmulsd xmm6, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 7, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xab, 0x59, 0x7b, 0x08}},  // vmulsd xmm7, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 8, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x43, 0x08}},  // vmulsd xmm8, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 9, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x4b, 0x08}},  // vmulsd xmm9, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 10, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x53, 0x08}},  // vmulsd xmm10, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 11, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x5b, 0x08}},  // vmulsd xmm11, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 12, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x63, 0x08}},  // vmulsd xmm12, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 13, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x6b, 0x08}},  // vmulsd xmm13, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 14, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x73, 0x08}},  // vmulsd xmm14, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 15, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x2b, 0x59, 0x7b, 0x08}},  // vmulsd xmm15, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 2, 2, 0, 0, 255, 1, 0, 10, 4, {0xc5, 0xab, 0x59, 0x10}},  // vmulsd xmm2, xmm10, qword ptr [rax]
    {Form::ThreeLoad, 2, 2, 0, 4, 255, 1, 8, 10, 6, {0xc5, 0xab, 0x59, 0x54, 0x24, 0x08}},  // vmulsd xmm2, xmm10, qword ptr [rsp + 8]
    {Form::ThreeLoad, 2, 2, 0, 13, 255, 1, 0, 10, 6, {0xc4, 0xc1, 0x2b, 0x59, 0x55, 0x00}},  // vmulsd xmm2, xmm10, qword ptr [r13]
    {Form::ThreeLoad, 2, 2, 0, 12, 9, 8, -4096, 10, 10, {0xc4, 0x81, 0x2b, 0x59, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmulsd xmm2, xmm10, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 2, 2, 0, 5, 255, 1, 74565, 10, 8, {0xc5, 0xab, 0x59, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmulsd xmm2, xmm10, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 2, 9, 0, 0, 255, 1, 0, 10, 4, {0xc5, 0x2b, 0x59, 0x08}},  // vmulsd xmm9, xmm10, qword ptr [rax]
    {Form::ThreeLoad, 2, 9, 0, 4, 255, 1, 8, 10, 6, {0xc5, 0x2b, 0x59, 0x4c, 0x24, 0x08}},  // vmulsd xmm9, xmm10, qword ptr [rsp + 8]
    {Form::ThreeLoad, 2, 9, 0, 13, 255, 1, 0, 10, 6, {0xc4, 0x41, 0x2b, 0x59, 0x4d, 0x00}},  // vmulsd xmm9, xmm10, qword ptr [r13]
    {Form::ThreeLoad, 2, 9, 0, 12, 9, 8, -4096, 10, 10, {0xc4, 0x01, 0x2b, 0x59, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmulsd xmm9, xmm10, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 2, 9, 0, 5, 255, 1, 74565, 10, 8, {0xc5, 0x2b, 0x59, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmulsd xmm9, xmm10, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 3, 0, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x43, 0x08}},  // vdivsd xmm0, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 1, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x4b, 0x08}},  // vdivsd xmm1, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 2, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x53, 0x08}},  // vdivsd xmm2, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 3, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x5b, 0x08}},  // vdivsd xmm3, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 4, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x63, 0x08}},  // vdivsd xmm4, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 5, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x6b, 0x08}},  // vdivsd xmm5, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 6, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x73, 0x08}},  // vdivsd xmm6, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 7, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0xe3, 0x5e, 0x7b, 0x08}},  // vdivsd xmm7, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 8, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x43, 0x08}},  // vdivsd xmm8, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 9, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x4b, 0x08}},  // vdivsd xmm9, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 10, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x53, 0x08}},  // vdivsd xmm10, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 11, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x5b, 0x08}},  // vdivsd xmm11, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 12, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x63, 0x08}},  // vdivsd xmm12, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 13, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x6b, 0x08}},  // vdivsd xmm13, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 14, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x73, 0x08}},  // vdivsd xmm14, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 15, 0, 3, 255, 1, 8, 3, 5, {0xc5, 0x63, 0x5e, 0x7b, 0x08}},  // vdivsd xmm15, xmm3, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 2, 0, 0, 255, 1, 0, 3, 4, {0xc5, 0xe3, 0x5e, 0x10}},  // vdivsd xmm2, xmm3, qword ptr [rax]
    {Form::ThreeLoad, 3, 2, 0, 4, 255, 1, 8, 3, 6, {0xc5, 0xe3, 0x5e, 0x54, 0x24, 0x08}},  // vdivsd xmm2, xmm3, qword ptr [rsp + 8]
    {Form::ThreeLoad, 3, 2, 0, 13, 255, 1, 0, 3, 6, {0xc4, 0xc1, 0x63, 0x5e, 0x55, 0x00}},  // vdivsd xmm2, xmm3, qword ptr [r13]
    {Form::ThreeLoad, 3, 2, 0, 12, 9, 8, -4096, 3, 10, {0xc4, 0x81, 0x63, 0x5e, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vdivsd xmm2, xmm3, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 3, 2, 0, 5, 255, 1, 74565, 3, 8, {0xc5, 0xe3, 0x5e, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vdivsd xmm2, xmm3, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 3, 9, 0, 0, 255, 1, 0, 3, 4, {0xc5, 0x63, 0x5e, 0x08}},  // vdivsd xmm9, xmm3, qword ptr [rax]
    {Form::ThreeLoad, 3, 9, 0, 4, 255, 1, 8, 3, 6, {0xc5, 0x63, 0x5e, 0x4c, 0x24, 0x08}},  // vdivsd xmm9, xmm3, qword ptr [rsp + 8]
    {Form::ThreeLoad, 3, 9, 0, 13, 255, 1, 0, 3, 6, {0xc4, 0x41, 0x63, 0x5e, 0x4d, 0x00}},  // vdivsd xmm9, xmm3, qword ptr [r13]
    {Form::ThreeLoad, 3, 9, 0, 12, 9, 8, -4096, 3, 10, {0xc4, 0x01, 0x63, 0x5e, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vdivsd xmm9, xmm3, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 3, 9, 0, 5, 255, 1, 74565, 3, 8, {0xc5, 0x63, 0x5e, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vdivsd xmm9, xmm3, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 3, 0, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x43, 0x08}},  // vdivsd xmm0, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 1, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x4b, 0x08}},  // vdivsd xmm1, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 2, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x53, 0x08}},  // vdivsd xmm2, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 3, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x5b, 0x08}},  // vdivsd xmm3, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 4, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x63, 0x08}},  // vdivsd xmm4, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 5, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x6b, 0x08}},  // vdivsd xmm5, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 6, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x73, 0x08}},  // vdivsd xmm6, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 7, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0xa3, 0x5e, 0x7b, 0x08}},  // vdivsd xmm7, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 8, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x43, 0x08}},  // vdivsd xmm8, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 9, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x4b, 0x08}},  // vdivsd xmm9, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 10, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x53, 0x08}},  // vdivsd xmm10, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 11, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x5b, 0x08}},  // vdivsd xmm11, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 12, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x63, 0x08}},  // vdivsd xmm12, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 13, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x6b, 0x08}},  // vdivsd xmm13, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 14, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x73, 0x08}},  // vdivsd xmm14, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 15, 0, 3, 255, 1, 8, 11, 5, {0xc5, 0x23, 0x5e, 0x7b, 0x08}},  // vdivsd xmm15, xmm11, qword ptr [rbx + 8]
    {Form::ThreeLoad, 3, 2, 0, 0, 255, 1, 0, 11, 4, {0xc5, 0xa3, 0x5e, 0x10}},  // vdivsd xmm2, xmm11, qword ptr [rax]
    {Form::ThreeLoad, 3, 2, 0, 4, 255, 1, 8, 11, 6, {0xc5, 0xa3, 0x5e, 0x54, 0x24, 0x08}},  // vdivsd xmm2, xmm11, qword ptr [rsp + 8]
    {Form::ThreeLoad, 3, 2, 0, 13, 255, 1, 0, 11, 6, {0xc4, 0xc1, 0x23, 0x5e, 0x55, 0x00}},  // vdivsd xmm2, xmm11, qword ptr [r13]
    {Form::ThreeLoad, 3, 2, 0, 12, 9, 8, -4096, 11, 10, {0xc4, 0x81, 0x23, 0x5e, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vdivsd xmm2, xmm11, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 3, 2, 0, 5, 255, 1, 74565, 11, 8, {0xc5, 0xa3, 0x5e, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vdivsd xmm2, xmm11, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 3, 9, 0, 0, 255, 1, 0, 11, 4, {0xc5, 0x23, 0x5e, 0x08}},  // vdivsd xmm9, xmm11, qword ptr [rax]
    {Form::ThreeLoad, 3, 9, 0, 4, 255, 1, 8, 11, 6, {0xc5, 0x23, 0x5e, 0x4c, 0x24, 0x08}},  // vdivsd xmm9, xmm11, qword ptr [rsp + 8]
    {Form::ThreeLoad, 3, 9, 0, 13, 255, 1, 0, 11, 6, {0xc4, 0x41, 0x23, 0x5e, 0x4d, 0x00}},  // vdivsd xmm9, xmm11, qword ptr [r13]
    {Form::ThreeLoad, 3, 9, 0, 12, 9, 8, -4096, 11, 10, {0xc4, 0x01, 0x23, 0x5e, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vdivsd xmm9, xmm11, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 3, 9, 0, 5, 255, 1, 74565, 11, 8, {0xc5, 0x23, 0x5e, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vdivsd xmm9, xmm11, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 4, 0, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x43, 0x08}},  // vminsd xmm0, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 1, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x4b, 0x08}},  // vminsd xmm1, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 2, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x53, 0x08}},  // vminsd xmm2, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 3, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x5b, 0x08}},  // vminsd xmm3, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 4, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x63, 0x08}},  // vminsd xmm4, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 5, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x6b, 0x08}},  // vminsd xmm5, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 6, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x73, 0x08}},  // vminsd xmm6, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 7, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0xdb, 0x5d, 0x7b, 0x08}},  // vminsd xmm7, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 8, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x43, 0x08}},  // vminsd xmm8, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 9, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x4b, 0x08}},  // vminsd xmm9, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 10, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x53, 0x08}},  // vminsd xmm10, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 11, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x5b, 0x08}},  // vminsd xmm11, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 12, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x63, 0x08}},  // vminsd xmm12, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 13, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x6b, 0x08}},  // vminsd xmm13, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 14, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x73, 0x08}},  // vminsd xmm14, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 15, 0, 3, 255, 1, 8, 4, 5, {0xc5, 0x5b, 0x5d, 0x7b, 0x08}},  // vminsd xmm15, xmm4, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 2, 0, 0, 255, 1, 0, 4, 4, {0xc5, 0xdb, 0x5d, 0x10}},  // vminsd xmm2, xmm4, qword ptr [rax]
    {Form::ThreeLoad, 4, 2, 0, 4, 255, 1, 8, 4, 6, {0xc5, 0xdb, 0x5d, 0x54, 0x24, 0x08}},  // vminsd xmm2, xmm4, qword ptr [rsp + 8]
    {Form::ThreeLoad, 4, 2, 0, 13, 255, 1, 0, 4, 6, {0xc4, 0xc1, 0x5b, 0x5d, 0x55, 0x00}},  // vminsd xmm2, xmm4, qword ptr [r13]
    {Form::ThreeLoad, 4, 2, 0, 12, 9, 8, -4096, 4, 10, {0xc4, 0x81, 0x5b, 0x5d, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vminsd xmm2, xmm4, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 4, 2, 0, 5, 255, 1, 74565, 4, 8, {0xc5, 0xdb, 0x5d, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vminsd xmm2, xmm4, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 4, 9, 0, 0, 255, 1, 0, 4, 4, {0xc5, 0x5b, 0x5d, 0x08}},  // vminsd xmm9, xmm4, qword ptr [rax]
    {Form::ThreeLoad, 4, 9, 0, 4, 255, 1, 8, 4, 6, {0xc5, 0x5b, 0x5d, 0x4c, 0x24, 0x08}},  // vminsd xmm9, xmm4, qword ptr [rsp + 8]
    {Form::ThreeLoad, 4, 9, 0, 13, 255, 1, 0, 4, 6, {0xc4, 0x41, 0x5b, 0x5d, 0x4d, 0x00}},  // vminsd xmm9, xmm4, qword ptr [r13]
    {Form::ThreeLoad, 4, 9, 0, 12, 9, 8, -4096, 4, 10, {0xc4, 0x01, 0x5b, 0x5d, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vminsd xmm9, xmm4, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 4, 9, 0, 5, 255, 1, 74565, 4, 8, {0xc5, 0x5b, 0x5d, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vminsd xmm9, xmm4, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 4, 0, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x43, 0x08}},  // vminsd xmm0, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 1, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x4b, 0x08}},  // vminsd xmm1, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 2, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x53, 0x08}},  // vminsd xmm2, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 3, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x5b, 0x08}},  // vminsd xmm3, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 4, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x63, 0x08}},  // vminsd xmm4, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 5, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x6b, 0x08}},  // vminsd xmm5, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 6, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x73, 0x08}},  // vminsd xmm6, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 7, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x9b, 0x5d, 0x7b, 0x08}},  // vminsd xmm7, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 8, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x43, 0x08}},  // vminsd xmm8, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 9, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x4b, 0x08}},  // vminsd xmm9, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 10, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x53, 0x08}},  // vminsd xmm10, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 11, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x5b, 0x08}},  // vminsd xmm11, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 12, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x63, 0x08}},  // vminsd xmm12, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 13, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x6b, 0x08}},  // vminsd xmm13, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 14, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x73, 0x08}},  // vminsd xmm14, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 15, 0, 3, 255, 1, 8, 12, 5, {0xc5, 0x1b, 0x5d, 0x7b, 0x08}},  // vminsd xmm15, xmm12, qword ptr [rbx + 8]
    {Form::ThreeLoad, 4, 2, 0, 0, 255, 1, 0, 12, 4, {0xc5, 0x9b, 0x5d, 0x10}},  // vminsd xmm2, xmm12, qword ptr [rax]
    {Form::ThreeLoad, 4, 2, 0, 4, 255, 1, 8, 12, 6, {0xc5, 0x9b, 0x5d, 0x54, 0x24, 0x08}},  // vminsd xmm2, xmm12, qword ptr [rsp + 8]
    {Form::ThreeLoad, 4, 2, 0, 13, 255, 1, 0, 12, 6, {0xc4, 0xc1, 0x1b, 0x5d, 0x55, 0x00}},  // vminsd xmm2, xmm12, qword ptr [r13]
    {Form::ThreeLoad, 4, 2, 0, 12, 9, 8, -4096, 12, 10, {0xc4, 0x81, 0x1b, 0x5d, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vminsd xmm2, xmm12, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 4, 2, 0, 5, 255, 1, 74565, 12, 8, {0xc5, 0x9b, 0x5d, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vminsd xmm2, xmm12, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 4, 9, 0, 0, 255, 1, 0, 12, 4, {0xc5, 0x1b, 0x5d, 0x08}},  // vminsd xmm9, xmm12, qword ptr [rax]
    {Form::ThreeLoad, 4, 9, 0, 4, 255, 1, 8, 12, 6, {0xc5, 0x1b, 0x5d, 0x4c, 0x24, 0x08}},  // vminsd xmm9, xmm12, qword ptr [rsp + 8]
    {Form::ThreeLoad, 4, 9, 0, 13, 255, 1, 0, 12, 6, {0xc4, 0x41, 0x1b, 0x5d, 0x4d, 0x00}},  // vminsd xmm9, xmm12, qword ptr [r13]
    {Form::ThreeLoad, 4, 9, 0, 12, 9, 8, -4096, 12, 10, {0xc4, 0x01, 0x1b, 0x5d, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vminsd xmm9, xmm12, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 4, 9, 0, 5, 255, 1, 74565, 12, 8, {0xc5, 0x1b, 0x5d, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vminsd xmm9, xmm12, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 5, 0, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x43, 0x08}},  // vmaxsd xmm0, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 1, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x4b, 0x08}},  // vmaxsd xmm1, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 2, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x53, 0x08}},  // vmaxsd xmm2, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 3, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x5b, 0x08}},  // vmaxsd xmm3, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 4, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x63, 0x08}},  // vmaxsd xmm4, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 5, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x6b, 0x08}},  // vmaxsd xmm5, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 6, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x73, 0x08}},  // vmaxsd xmm6, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 7, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0xd3, 0x5f, 0x7b, 0x08}},  // vmaxsd xmm7, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 8, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x43, 0x08}},  // vmaxsd xmm8, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 9, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x4b, 0x08}},  // vmaxsd xmm9, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 10, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x53, 0x08}},  // vmaxsd xmm10, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 11, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x5b, 0x08}},  // vmaxsd xmm11, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 12, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x63, 0x08}},  // vmaxsd xmm12, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 13, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x6b, 0x08}},  // vmaxsd xmm13, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 14, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x73, 0x08}},  // vmaxsd xmm14, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 15, 0, 3, 255, 1, 8, 5, 5, {0xc5, 0x53, 0x5f, 0x7b, 0x08}},  // vmaxsd xmm15, xmm5, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 2, 0, 0, 255, 1, 0, 5, 4, {0xc5, 0xd3, 0x5f, 0x10}},  // vmaxsd xmm2, xmm5, qword ptr [rax]
    {Form::ThreeLoad, 5, 2, 0, 4, 255, 1, 8, 5, 6, {0xc5, 0xd3, 0x5f, 0x54, 0x24, 0x08}},  // vmaxsd xmm2, xmm5, qword ptr [rsp + 8]
    {Form::ThreeLoad, 5, 2, 0, 13, 255, 1, 0, 5, 6, {0xc4, 0xc1, 0x53, 0x5f, 0x55, 0x00}},  // vmaxsd xmm2, xmm5, qword ptr [r13]
    {Form::ThreeLoad, 5, 2, 0, 12, 9, 8, -4096, 5, 10, {0xc4, 0x81, 0x53, 0x5f, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmaxsd xmm2, xmm5, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 5, 2, 0, 5, 255, 1, 74565, 5, 8, {0xc5, 0xd3, 0x5f, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmaxsd xmm2, xmm5, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 5, 9, 0, 0, 255, 1, 0, 5, 4, {0xc5, 0x53, 0x5f, 0x08}},  // vmaxsd xmm9, xmm5, qword ptr [rax]
    {Form::ThreeLoad, 5, 9, 0, 4, 255, 1, 8, 5, 6, {0xc5, 0x53, 0x5f, 0x4c, 0x24, 0x08}},  // vmaxsd xmm9, xmm5, qword ptr [rsp + 8]
    {Form::ThreeLoad, 5, 9, 0, 13, 255, 1, 0, 5, 6, {0xc4, 0x41, 0x53, 0x5f, 0x4d, 0x00}},  // vmaxsd xmm9, xmm5, qword ptr [r13]
    {Form::ThreeLoad, 5, 9, 0, 12, 9, 8, -4096, 5, 10, {0xc4, 0x01, 0x53, 0x5f, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmaxsd xmm9, xmm5, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 5, 9, 0, 5, 255, 1, 74565, 5, 8, {0xc5, 0x53, 0x5f, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmaxsd xmm9, xmm5, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 5, 0, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x43, 0x08}},  // vmaxsd xmm0, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 1, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x4b, 0x08}},  // vmaxsd xmm1, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 2, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x53, 0x08}},  // vmaxsd xmm2, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 3, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x5b, 0x08}},  // vmaxsd xmm3, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 4, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x63, 0x08}},  // vmaxsd xmm4, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 5, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x6b, 0x08}},  // vmaxsd xmm5, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 6, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x73, 0x08}},  // vmaxsd xmm6, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 7, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x93, 0x5f, 0x7b, 0x08}},  // vmaxsd xmm7, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 8, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x43, 0x08}},  // vmaxsd xmm8, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 9, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x4b, 0x08}},  // vmaxsd xmm9, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 10, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x53, 0x08}},  // vmaxsd xmm10, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 11, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x5b, 0x08}},  // vmaxsd xmm11, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 12, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x63, 0x08}},  // vmaxsd xmm12, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 13, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x6b, 0x08}},  // vmaxsd xmm13, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 14, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x73, 0x08}},  // vmaxsd xmm14, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 15, 0, 3, 255, 1, 8, 13, 5, {0xc5, 0x13, 0x5f, 0x7b, 0x08}},  // vmaxsd xmm15, xmm13, qword ptr [rbx + 8]
    {Form::ThreeLoad, 5, 2, 0, 0, 255, 1, 0, 13, 4, {0xc5, 0x93, 0x5f, 0x10}},  // vmaxsd xmm2, xmm13, qword ptr [rax]
    {Form::ThreeLoad, 5, 2, 0, 4, 255, 1, 8, 13, 6, {0xc5, 0x93, 0x5f, 0x54, 0x24, 0x08}},  // vmaxsd xmm2, xmm13, qword ptr [rsp + 8]
    {Form::ThreeLoad, 5, 2, 0, 13, 255, 1, 0, 13, 6, {0xc4, 0xc1, 0x13, 0x5f, 0x55, 0x00}},  // vmaxsd xmm2, xmm13, qword ptr [r13]
    {Form::ThreeLoad, 5, 2, 0, 12, 9, 8, -4096, 13, 10, {0xc4, 0x81, 0x13, 0x5f, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmaxsd xmm2, xmm13, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 5, 2, 0, 5, 255, 1, 74565, 13, 8, {0xc5, 0x93, 0x5f, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmaxsd xmm2, xmm13, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 5, 9, 0, 0, 255, 1, 0, 13, 4, {0xc5, 0x13, 0x5f, 0x08}},  // vmaxsd xmm9, xmm13, qword ptr [rax]
    {Form::ThreeLoad, 5, 9, 0, 4, 255, 1, 8, 13, 6, {0xc5, 0x13, 0x5f, 0x4c, 0x24, 0x08}},  // vmaxsd xmm9, xmm13, qword ptr [rsp + 8]
    {Form::ThreeLoad, 5, 9, 0, 13, 255, 1, 0, 13, 6, {0xc4, 0x41, 0x13, 0x5f, 0x4d, 0x00}},  // vmaxsd xmm9, xmm13, qword ptr [r13]
    {Form::ThreeLoad, 5, 9, 0, 12, 9, 8, -4096, 13, 10, {0xc4, 0x01, 0x13, 0x5f, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmaxsd xmm9, xmm13, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 5, 9, 0, 5, 255, 1, 74565, 13, 8, {0xc5, 0x13, 0x5f, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmaxsd xmm9, xmm13, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 6, 0, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x43, 0x08}},  // vsqrtsd xmm0, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 1, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x4b, 0x08}},  // vsqrtsd xmm1, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 2, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x53, 0x08}},  // vsqrtsd xmm2, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 3, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x5b, 0x08}},  // vsqrtsd xmm3, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 4, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x63, 0x08}},  // vsqrtsd xmm4, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 5, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x6b, 0x08}},  // vsqrtsd xmm5, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 6, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x73, 0x08}},  // vsqrtsd xmm6, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 7, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0xcb, 0x51, 0x7b, 0x08}},  // vsqrtsd xmm7, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 8, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x43, 0x08}},  // vsqrtsd xmm8, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 9, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x4b, 0x08}},  // vsqrtsd xmm9, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 10, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x53, 0x08}},  // vsqrtsd xmm10, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 11, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x5b, 0x08}},  // vsqrtsd xmm11, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 12, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x63, 0x08}},  // vsqrtsd xmm12, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 13, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x6b, 0x08}},  // vsqrtsd xmm13, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 14, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x73, 0x08}},  // vsqrtsd xmm14, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 15, 0, 3, 255, 1, 8, 6, 5, {0xc5, 0x4b, 0x51, 0x7b, 0x08}},  // vsqrtsd xmm15, xmm6, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 2, 0, 0, 255, 1, 0, 6, 4, {0xc5, 0xcb, 0x51, 0x10}},  // vsqrtsd xmm2, xmm6, qword ptr [rax]
    {Form::ThreeLoad, 6, 2, 0, 4, 255, 1, 8, 6, 6, {0xc5, 0xcb, 0x51, 0x54, 0x24, 0x08}},  // vsqrtsd xmm2, xmm6, qword ptr [rsp + 8]
    {Form::ThreeLoad, 6, 2, 0, 13, 255, 1, 0, 6, 6, {0xc4, 0xc1, 0x4b, 0x51, 0x55, 0x00}},  // vsqrtsd xmm2, xmm6, qword ptr [r13]
    {Form::ThreeLoad, 6, 2, 0, 12, 9, 8, -4096, 6, 10, {0xc4, 0x81, 0x4b, 0x51, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsqrtsd xmm2, xmm6, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 6, 2, 0, 5, 255, 1, 74565, 6, 8, {0xc5, 0xcb, 0x51, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vsqrtsd xmm2, xmm6, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 6, 9, 0, 0, 255, 1, 0, 6, 4, {0xc5, 0x4b, 0x51, 0x08}},  // vsqrtsd xmm9, xmm6, qword ptr [rax]
    {Form::ThreeLoad, 6, 9, 0, 4, 255, 1, 8, 6, 6, {0xc5, 0x4b, 0x51, 0x4c, 0x24, 0x08}},  // vsqrtsd xmm9, xmm6, qword ptr [rsp + 8]
    {Form::ThreeLoad, 6, 9, 0, 13, 255, 1, 0, 6, 6, {0xc4, 0x41, 0x4b, 0x51, 0x4d, 0x00}},  // vsqrtsd xmm9, xmm6, qword ptr [r13]
    {Form::ThreeLoad, 6, 9, 0, 12, 9, 8, -4096, 6, 10, {0xc4, 0x01, 0x4b, 0x51, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsqrtsd xmm9, xmm6, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 6, 9, 0, 5, 255, 1, 74565, 6, 8, {0xc5, 0x4b, 0x51, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vsqrtsd xmm9, xmm6, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 6, 0, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x43, 0x08}},  // vsqrtsd xmm0, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 1, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x4b, 0x08}},  // vsqrtsd xmm1, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 2, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x53, 0x08}},  // vsqrtsd xmm2, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 3, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x5b, 0x08}},  // vsqrtsd xmm3, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 4, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x63, 0x08}},  // vsqrtsd xmm4, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 5, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x6b, 0x08}},  // vsqrtsd xmm5, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 6, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x73, 0x08}},  // vsqrtsd xmm6, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 7, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x8b, 0x51, 0x7b, 0x08}},  // vsqrtsd xmm7, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 8, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x43, 0x08}},  // vsqrtsd xmm8, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 9, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x4b, 0x08}},  // vsqrtsd xmm9, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 10, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x53, 0x08}},  // vsqrtsd xmm10, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 11, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x5b, 0x08}},  // vsqrtsd xmm11, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 12, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x63, 0x08}},  // vsqrtsd xmm12, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 13, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x6b, 0x08}},  // vsqrtsd xmm13, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 14, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x73, 0x08}},  // vsqrtsd xmm14, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 15, 0, 3, 255, 1, 8, 14, 5, {0xc5, 0x0b, 0x51, 0x7b, 0x08}},  // vsqrtsd xmm15, xmm14, qword ptr [rbx + 8]
    {Form::ThreeLoad, 6, 2, 0, 0, 255, 1, 0, 14, 4, {0xc5, 0x8b, 0x51, 0x10}},  // vsqrtsd xmm2, xmm14, qword ptr [rax]
    {Form::ThreeLoad, 6, 2, 0, 4, 255, 1, 8, 14, 6, {0xc5, 0x8b, 0x51, 0x54, 0x24, 0x08}},  // vsqrtsd xmm2, xmm14, qword ptr [rsp + 8]
    {Form::ThreeLoad, 6, 2, 0, 13, 255, 1, 0, 14, 6, {0xc4, 0xc1, 0x0b, 0x51, 0x55, 0x00}},  // vsqrtsd xmm2, xmm14, qword ptr [r13]
    {Form::ThreeLoad, 6, 2, 0, 12, 9, 8, -4096, 14, 10, {0xc4, 0x81, 0x0b, 0x51, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsqrtsd xmm2, xmm14, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 6, 2, 0, 5, 255, 1, 74565, 14, 8, {0xc5, 0x8b, 0x51, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vsqrtsd xmm2, xmm14, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 6, 9, 0, 0, 255, 1, 0, 14, 4, {0xc5, 0x0b, 0x51, 0x08}},  // vsqrtsd xmm9, xmm14, qword ptr [rax]
    {Form::ThreeLoad, 6, 9, 0, 4, 255, 1, 8, 14, 6, {0xc5, 0x0b, 0x51, 0x4c, 0x24, 0x08}},  // vsqrtsd xmm9, xmm14, qword ptr [rsp + 8]
    {Form::ThreeLoad, 6, 9, 0, 13, 255, 1, 0, 14, 6, {0xc4, 0x41, 0x0b, 0x51, 0x4d, 0x00}},  // vsqrtsd xmm9, xmm14, qword ptr [r13]
    {Form::ThreeLoad, 6, 9, 0, 12, 9, 8, -4096, 14, 10, {0xc4, 0x01, 0x0b, 0x51, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vsqrtsd xmm9, xmm14, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 6, 9, 0, 5, 255, 1, 74565, 14, 8, {0xc5, 0x0b, 0x51, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vsqrtsd xmm9, xmm14, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 7, 0, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x43, 0x08}},  // vandpd xmm0, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 1, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x4b, 0x08}},  // vandpd xmm1, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 2, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x53, 0x08}},  // vandpd xmm2, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 3, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x5b, 0x08}},  // vandpd xmm3, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 4, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x63, 0x08}},  // vandpd xmm4, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 5, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x6b, 0x08}},  // vandpd xmm5, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 6, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x73, 0x08}},  // vandpd xmm6, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 7, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0xc1, 0x54, 0x7b, 0x08}},  // vandpd xmm7, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 8, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x43, 0x08}},  // vandpd xmm8, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 9, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x4b, 0x08}},  // vandpd xmm9, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 10, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x53, 0x08}},  // vandpd xmm10, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 11, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x5b, 0x08}},  // vandpd xmm11, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 12, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x63, 0x08}},  // vandpd xmm12, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 13, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x6b, 0x08}},  // vandpd xmm13, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 14, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x73, 0x08}},  // vandpd xmm14, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 15, 0, 3, 255, 1, 8, 7, 5, {0xc5, 0x41, 0x54, 0x7b, 0x08}},  // vandpd xmm15, xmm7, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 2, 0, 0, 255, 1, 0, 7, 4, {0xc5, 0xc1, 0x54, 0x10}},  // vandpd xmm2, xmm7, xmmword ptr [rax]
    {Form::ThreeLoad, 7, 2, 0, 4, 255, 1, 8, 7, 6, {0xc5, 0xc1, 0x54, 0x54, 0x24, 0x08}},  // vandpd xmm2, xmm7, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 7, 2, 0, 13, 255, 1, 0, 7, 6, {0xc4, 0xc1, 0x41, 0x54, 0x55, 0x00}},  // vandpd xmm2, xmm7, xmmword ptr [r13]
    {Form::ThreeLoad, 7, 2, 0, 12, 9, 8, -4096, 7, 10, {0xc4, 0x81, 0x41, 0x54, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vandpd xmm2, xmm7, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 7, 2, 0, 5, 255, 1, 74565, 7, 8, {0xc5, 0xc1, 0x54, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vandpd xmm2, xmm7, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 7, 9, 0, 0, 255, 1, 0, 7, 4, {0xc5, 0x41, 0x54, 0x08}},  // vandpd xmm9, xmm7, xmmword ptr [rax]
    {Form::ThreeLoad, 7, 9, 0, 4, 255, 1, 8, 7, 6, {0xc5, 0x41, 0x54, 0x4c, 0x24, 0x08}},  // vandpd xmm9, xmm7, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 7, 9, 0, 13, 255, 1, 0, 7, 6, {0xc4, 0x41, 0x41, 0x54, 0x4d, 0x00}},  // vandpd xmm9, xmm7, xmmword ptr [r13]
    {Form::ThreeLoad, 7, 9, 0, 12, 9, 8, -4096, 7, 10, {0xc4, 0x01, 0x41, 0x54, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vandpd xmm9, xmm7, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 7, 9, 0, 5, 255, 1, 74565, 7, 8, {0xc5, 0x41, 0x54, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vandpd xmm9, xmm7, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 7, 0, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x43, 0x08}},  // vandpd xmm0, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 1, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x4b, 0x08}},  // vandpd xmm1, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 2, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x53, 0x08}},  // vandpd xmm2, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 3, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x5b, 0x08}},  // vandpd xmm3, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 4, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x63, 0x08}},  // vandpd xmm4, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 5, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x6b, 0x08}},  // vandpd xmm5, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 6, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x73, 0x08}},  // vandpd xmm6, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 7, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x81, 0x54, 0x7b, 0x08}},  // vandpd xmm7, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 8, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x43, 0x08}},  // vandpd xmm8, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 9, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x4b, 0x08}},  // vandpd xmm9, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 10, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x53, 0x08}},  // vandpd xmm10, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 11, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x5b, 0x08}},  // vandpd xmm11, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 12, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x63, 0x08}},  // vandpd xmm12, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 13, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x6b, 0x08}},  // vandpd xmm13, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 14, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x73, 0x08}},  // vandpd xmm14, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 15, 0, 3, 255, 1, 8, 15, 5, {0xc5, 0x01, 0x54, 0x7b, 0x08}},  // vandpd xmm15, xmm15, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 7, 2, 0, 0, 255, 1, 0, 15, 4, {0xc5, 0x81, 0x54, 0x10}},  // vandpd xmm2, xmm15, xmmword ptr [rax]
    {Form::ThreeLoad, 7, 2, 0, 4, 255, 1, 8, 15, 6, {0xc5, 0x81, 0x54, 0x54, 0x24, 0x08}},  // vandpd xmm2, xmm15, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 7, 2, 0, 13, 255, 1, 0, 15, 6, {0xc4, 0xc1, 0x01, 0x54, 0x55, 0x00}},  // vandpd xmm2, xmm15, xmmword ptr [r13]
    {Form::ThreeLoad, 7, 2, 0, 12, 9, 8, -4096, 15, 10, {0xc4, 0x81, 0x01, 0x54, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vandpd xmm2, xmm15, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 7, 2, 0, 5, 255, 1, 74565, 15, 8, {0xc5, 0x81, 0x54, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vandpd xmm2, xmm15, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 7, 9, 0, 0, 255, 1, 0, 15, 4, {0xc5, 0x01, 0x54, 0x08}},  // vandpd xmm9, xmm15, xmmword ptr [rax]
    {Form::ThreeLoad, 7, 9, 0, 4, 255, 1, 8, 15, 6, {0xc5, 0x01, 0x54, 0x4c, 0x24, 0x08}},  // vandpd xmm9, xmm15, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 7, 9, 0, 13, 255, 1, 0, 15, 6, {0xc4, 0x41, 0x01, 0x54, 0x4d, 0x00}},  // vandpd xmm9, xmm15, xmmword ptr [r13]
    {Form::ThreeLoad, 7, 9, 0, 12, 9, 8, -4096, 15, 10, {0xc4, 0x01, 0x01, 0x54, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vandpd xmm9, xmm15, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 7, 9, 0, 5, 255, 1, 74565, 15, 8, {0xc5, 0x01, 0x54, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vandpd xmm9, xmm15, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 8, 0, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x43, 0x08}},  // vxorps xmm0, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 1, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x4b, 0x08}},  // vxorps xmm1, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 2, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x53, 0x08}},  // vxorps xmm2, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 3, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x5b, 0x08}},  // vxorps xmm3, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 4, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x63, 0x08}},  // vxorps xmm4, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 5, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x6b, 0x08}},  // vxorps xmm5, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 6, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x73, 0x08}},  // vxorps xmm6, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 7, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0xf8, 0x57, 0x7b, 0x08}},  // vxorps xmm7, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 8, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x43, 0x08}},  // vxorps xmm8, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 9, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x4b, 0x08}},  // vxorps xmm9, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 10, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x53, 0x08}},  // vxorps xmm10, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 11, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x5b, 0x08}},  // vxorps xmm11, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 12, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x63, 0x08}},  // vxorps xmm12, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 13, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x6b, 0x08}},  // vxorps xmm13, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 14, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x73, 0x08}},  // vxorps xmm14, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 15, 0, 3, 255, 1, 8, 0, 5, {0xc5, 0x78, 0x57, 0x7b, 0x08}},  // vxorps xmm15, xmm0, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 2, 0, 0, 255, 1, 0, 0, 4, {0xc5, 0xf8, 0x57, 0x10}},  // vxorps xmm2, xmm0, xmmword ptr [rax]
    {Form::ThreeLoad, 8, 2, 0, 4, 255, 1, 8, 0, 6, {0xc5, 0xf8, 0x57, 0x54, 0x24, 0x08}},  // vxorps xmm2, xmm0, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 8, 2, 0, 13, 255, 1, 0, 0, 6, {0xc4, 0xc1, 0x78, 0x57, 0x55, 0x00}},  // vxorps xmm2, xmm0, xmmword ptr [r13]
    {Form::ThreeLoad, 8, 2, 0, 12, 9, 8, -4096, 0, 10, {0xc4, 0x81, 0x78, 0x57, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vxorps xmm2, xmm0, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 8, 2, 0, 5, 255, 1, 74565, 0, 8, {0xc5, 0xf8, 0x57, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vxorps xmm2, xmm0, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 8, 9, 0, 0, 255, 1, 0, 0, 4, {0xc5, 0x78, 0x57, 0x08}},  // vxorps xmm9, xmm0, xmmword ptr [rax]
    {Form::ThreeLoad, 8, 9, 0, 4, 255, 1, 8, 0, 6, {0xc5, 0x78, 0x57, 0x4c, 0x24, 0x08}},  // vxorps xmm9, xmm0, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 8, 9, 0, 13, 255, 1, 0, 0, 6, {0xc4, 0x41, 0x78, 0x57, 0x4d, 0x00}},  // vxorps xmm9, xmm0, xmmword ptr [r13]
    {Form::ThreeLoad, 8, 9, 0, 12, 9, 8, -4096, 0, 10, {0xc4, 0x01, 0x78, 0x57, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vxorps xmm9, xmm0, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 8, 9, 0, 5, 255, 1, 74565, 0, 8, {0xc5, 0x78, 0x57, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vxorps xmm9, xmm0, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 8, 0, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x43, 0x08}},  // vxorps xmm0, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 1, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x4b, 0x08}},  // vxorps xmm1, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 2, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x53, 0x08}},  // vxorps xmm2, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 3, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x5b, 0x08}},  // vxorps xmm3, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 4, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x63, 0x08}},  // vxorps xmm4, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 5, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x6b, 0x08}},  // vxorps xmm5, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 6, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x73, 0x08}},  // vxorps xmm6, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 7, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0xb8, 0x57, 0x7b, 0x08}},  // vxorps xmm7, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 8, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x43, 0x08}},  // vxorps xmm8, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 9, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x4b, 0x08}},  // vxorps xmm9, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 10, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x53, 0x08}},  // vxorps xmm10, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 11, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x5b, 0x08}},  // vxorps xmm11, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 12, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x63, 0x08}},  // vxorps xmm12, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 13, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x6b, 0x08}},  // vxorps xmm13, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 14, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x73, 0x08}},  // vxorps xmm14, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 15, 0, 3, 255, 1, 8, 8, 5, {0xc5, 0x38, 0x57, 0x7b, 0x08}},  // vxorps xmm15, xmm8, xmmword ptr [rbx + 8]
    {Form::ThreeLoad, 8, 2, 0, 0, 255, 1, 0, 8, 4, {0xc5, 0xb8, 0x57, 0x10}},  // vxorps xmm2, xmm8, xmmword ptr [rax]
    {Form::ThreeLoad, 8, 2, 0, 4, 255, 1, 8, 8, 6, {0xc5, 0xb8, 0x57, 0x54, 0x24, 0x08}},  // vxorps xmm2, xmm8, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 8, 2, 0, 13, 255, 1, 0, 8, 6, {0xc4, 0xc1, 0x38, 0x57, 0x55, 0x00}},  // vxorps xmm2, xmm8, xmmword ptr [r13]
    {Form::ThreeLoad, 8, 2, 0, 12, 9, 8, -4096, 8, 10, {0xc4, 0x81, 0x38, 0x57, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vxorps xmm2, xmm8, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 8, 2, 0, 5, 255, 1, 74565, 8, 8, {0xc5, 0xb8, 0x57, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vxorps xmm2, xmm8, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 8, 9, 0, 0, 255, 1, 0, 8, 4, {0xc5, 0x38, 0x57, 0x08}},  // vxorps xmm9, xmm8, xmmword ptr [rax]
    {Form::ThreeLoad, 8, 9, 0, 4, 255, 1, 8, 8, 6, {0xc5, 0x38, 0x57, 0x4c, 0x24, 0x08}},  // vxorps xmm9, xmm8, xmmword ptr [rsp + 8]
    {Form::ThreeLoad, 8, 9, 0, 13, 255, 1, 0, 8, 6, {0xc4, 0x41, 0x38, 0x57, 0x4d, 0x00}},  // vxorps xmm9, xmm8, xmmword ptr [r13]
    {Form::ThreeLoad, 8, 9, 0, 12, 9, 8, -4096, 8, 10, {0xc4, 0x01, 0x38, 0x57, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vxorps xmm9, xmm8, xmmword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 8, 9, 0, 5, 255, 1, 74565, 8, 8, {0xc5, 0x38, 0x57, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vxorps xmm9, xmm8, xmmword ptr [rbp + 74565]
    {Form::ThreeLoad, 9, 0, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x43, 0x08}},  // vmovlpd xmm0, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 1, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x4b, 0x08}},  // vmovlpd xmm1, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 2, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x53, 0x08}},  // vmovlpd xmm2, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 3, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x5b, 0x08}},  // vmovlpd xmm3, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 4, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x63, 0x08}},  // vmovlpd xmm4, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 5, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x6b, 0x08}},  // vmovlpd xmm5, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 6, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x73, 0x08}},  // vmovlpd xmm6, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 7, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0xf1, 0x12, 0x7b, 0x08}},  // vmovlpd xmm7, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 8, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x43, 0x08}},  // vmovlpd xmm8, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 9, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x4b, 0x08}},  // vmovlpd xmm9, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 10, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x53, 0x08}},  // vmovlpd xmm10, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 11, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x5b, 0x08}},  // vmovlpd xmm11, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 12, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x63, 0x08}},  // vmovlpd xmm12, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 13, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x6b, 0x08}},  // vmovlpd xmm13, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 14, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x73, 0x08}},  // vmovlpd xmm14, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 15, 0, 3, 255, 1, 8, 1, 5, {0xc5, 0x71, 0x12, 0x7b, 0x08}},  // vmovlpd xmm15, xmm1, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 2, 0, 0, 255, 1, 0, 1, 4, {0xc5, 0xf1, 0x12, 0x10}},  // vmovlpd xmm2, xmm1, qword ptr [rax]
    {Form::ThreeLoad, 9, 2, 0, 4, 255, 1, 8, 1, 6, {0xc5, 0xf1, 0x12, 0x54, 0x24, 0x08}},  // vmovlpd xmm2, xmm1, qword ptr [rsp + 8]
    {Form::ThreeLoad, 9, 2, 0, 13, 255, 1, 0, 1, 6, {0xc4, 0xc1, 0x71, 0x12, 0x55, 0x00}},  // vmovlpd xmm2, xmm1, qword ptr [r13]
    {Form::ThreeLoad, 9, 2, 0, 12, 9, 8, -4096, 1, 10, {0xc4, 0x81, 0x71, 0x12, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovlpd xmm2, xmm1, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 9, 2, 0, 5, 255, 1, 74565, 1, 8, {0xc5, 0xf1, 0x12, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmovlpd xmm2, xmm1, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 9, 9, 0, 0, 255, 1, 0, 1, 4, {0xc5, 0x71, 0x12, 0x08}},  // vmovlpd xmm9, xmm1, qword ptr [rax]
    {Form::ThreeLoad, 9, 9, 0, 4, 255, 1, 8, 1, 6, {0xc5, 0x71, 0x12, 0x4c, 0x24, 0x08}},  // vmovlpd xmm9, xmm1, qword ptr [rsp + 8]
    {Form::ThreeLoad, 9, 9, 0, 13, 255, 1, 0, 1, 6, {0xc4, 0x41, 0x71, 0x12, 0x4d, 0x00}},  // vmovlpd xmm9, xmm1, qword ptr [r13]
    {Form::ThreeLoad, 9, 9, 0, 12, 9, 8, -4096, 1, 10, {0xc4, 0x01, 0x71, 0x12, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovlpd xmm9, xmm1, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 9, 9, 0, 5, 255, 1, 74565, 1, 8, {0xc5, 0x71, 0x12, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmovlpd xmm9, xmm1, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 9, 0, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x43, 0x08}},  // vmovlpd xmm0, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 1, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x4b, 0x08}},  // vmovlpd xmm1, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 2, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x53, 0x08}},  // vmovlpd xmm2, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 3, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x5b, 0x08}},  // vmovlpd xmm3, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 4, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x63, 0x08}},  // vmovlpd xmm4, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 5, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x6b, 0x08}},  // vmovlpd xmm5, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 6, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x73, 0x08}},  // vmovlpd xmm6, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 7, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0xb1, 0x12, 0x7b, 0x08}},  // vmovlpd xmm7, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 8, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x43, 0x08}},  // vmovlpd xmm8, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 9, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x4b, 0x08}},  // vmovlpd xmm9, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 10, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x53, 0x08}},  // vmovlpd xmm10, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 11, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x5b, 0x08}},  // vmovlpd xmm11, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 12, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x63, 0x08}},  // vmovlpd xmm12, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 13, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x6b, 0x08}},  // vmovlpd xmm13, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 14, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x73, 0x08}},  // vmovlpd xmm14, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 15, 0, 3, 255, 1, 8, 9, 5, {0xc5, 0x31, 0x12, 0x7b, 0x08}},  // vmovlpd xmm15, xmm9, qword ptr [rbx + 8]
    {Form::ThreeLoad, 9, 2, 0, 0, 255, 1, 0, 9, 4, {0xc5, 0xb1, 0x12, 0x10}},  // vmovlpd xmm2, xmm9, qword ptr [rax]
    {Form::ThreeLoad, 9, 2, 0, 4, 255, 1, 8, 9, 6, {0xc5, 0xb1, 0x12, 0x54, 0x24, 0x08}},  // vmovlpd xmm2, xmm9, qword ptr [rsp + 8]
    {Form::ThreeLoad, 9, 2, 0, 13, 255, 1, 0, 9, 6, {0xc4, 0xc1, 0x31, 0x12, 0x55, 0x00}},  // vmovlpd xmm2, xmm9, qword ptr [r13]
    {Form::ThreeLoad, 9, 2, 0, 12, 9, 8, -4096, 9, 10, {0xc4, 0x81, 0x31, 0x12, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovlpd xmm2, xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 9, 2, 0, 5, 255, 1, 74565, 9, 8, {0xc5, 0xb1, 0x12, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmovlpd xmm2, xmm9, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 9, 9, 0, 0, 255, 1, 0, 9, 4, {0xc5, 0x31, 0x12, 0x08}},  // vmovlpd xmm9, xmm9, qword ptr [rax]
    {Form::ThreeLoad, 9, 9, 0, 4, 255, 1, 8, 9, 6, {0xc5, 0x31, 0x12, 0x4c, 0x24, 0x08}},  // vmovlpd xmm9, xmm9, qword ptr [rsp + 8]
    {Form::ThreeLoad, 9, 9, 0, 13, 255, 1, 0, 9, 6, {0xc4, 0x41, 0x31, 0x12, 0x4d, 0x00}},  // vmovlpd xmm9, xmm9, qword ptr [r13]
    {Form::ThreeLoad, 9, 9, 0, 12, 9, 8, -4096, 9, 10, {0xc4, 0x01, 0x31, 0x12, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovlpd xmm9, xmm9, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 9, 9, 0, 5, 255, 1, 74565, 9, 8, {0xc5, 0x31, 0x12, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmovlpd xmm9, xmm9, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 10, 0, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x43, 0x08}},  // vmovhpd xmm0, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 1, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x4b, 0x08}},  // vmovhpd xmm1, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 2, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x53, 0x08}},  // vmovhpd xmm2, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 3, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x5b, 0x08}},  // vmovhpd xmm3, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 4, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x63, 0x08}},  // vmovhpd xmm4, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 5, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x6b, 0x08}},  // vmovhpd xmm5, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 6, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x73, 0x08}},  // vmovhpd xmm6, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 7, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0xe9, 0x16, 0x7b, 0x08}},  // vmovhpd xmm7, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 8, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x43, 0x08}},  // vmovhpd xmm8, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 9, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x4b, 0x08}},  // vmovhpd xmm9, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 10, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x53, 0x08}},  // vmovhpd xmm10, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 11, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x5b, 0x08}},  // vmovhpd xmm11, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 12, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x63, 0x08}},  // vmovhpd xmm12, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 13, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x6b, 0x08}},  // vmovhpd xmm13, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 14, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x73, 0x08}},  // vmovhpd xmm14, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 15, 0, 3, 255, 1, 8, 2, 5, {0xc5, 0x69, 0x16, 0x7b, 0x08}},  // vmovhpd xmm15, xmm2, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 2, 0, 0, 255, 1, 0, 2, 4, {0xc5, 0xe9, 0x16, 0x10}},  // vmovhpd xmm2, xmm2, qword ptr [rax]
    {Form::ThreeLoad, 10, 2, 0, 4, 255, 1, 8, 2, 6, {0xc5, 0xe9, 0x16, 0x54, 0x24, 0x08}},  // vmovhpd xmm2, xmm2, qword ptr [rsp + 8]
    {Form::ThreeLoad, 10, 2, 0, 13, 255, 1, 0, 2, 6, {0xc4, 0xc1, 0x69, 0x16, 0x55, 0x00}},  // vmovhpd xmm2, xmm2, qword ptr [r13]
    {Form::ThreeLoad, 10, 2, 0, 12, 9, 8, -4096, 2, 10, {0xc4, 0x81, 0x69, 0x16, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovhpd xmm2, xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 10, 2, 0, 5, 255, 1, 74565, 2, 8, {0xc5, 0xe9, 0x16, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmovhpd xmm2, xmm2, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 10, 9, 0, 0, 255, 1, 0, 2, 4, {0xc5, 0x69, 0x16, 0x08}},  // vmovhpd xmm9, xmm2, qword ptr [rax]
    {Form::ThreeLoad, 10, 9, 0, 4, 255, 1, 8, 2, 6, {0xc5, 0x69, 0x16, 0x4c, 0x24, 0x08}},  // vmovhpd xmm9, xmm2, qword ptr [rsp + 8]
    {Form::ThreeLoad, 10, 9, 0, 13, 255, 1, 0, 2, 6, {0xc4, 0x41, 0x69, 0x16, 0x4d, 0x00}},  // vmovhpd xmm9, xmm2, qword ptr [r13]
    {Form::ThreeLoad, 10, 9, 0, 12, 9, 8, -4096, 2, 10, {0xc4, 0x01, 0x69, 0x16, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovhpd xmm9, xmm2, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 10, 9, 0, 5, 255, 1, 74565, 2, 8, {0xc5, 0x69, 0x16, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmovhpd xmm9, xmm2, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 10, 0, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x43, 0x08}},  // vmovhpd xmm0, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 1, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x4b, 0x08}},  // vmovhpd xmm1, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 2, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x53, 0x08}},  // vmovhpd xmm2, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 3, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x5b, 0x08}},  // vmovhpd xmm3, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 4, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x63, 0x08}},  // vmovhpd xmm4, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 5, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x6b, 0x08}},  // vmovhpd xmm5, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 6, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x73, 0x08}},  // vmovhpd xmm6, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 7, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0xa9, 0x16, 0x7b, 0x08}},  // vmovhpd xmm7, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 8, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x43, 0x08}},  // vmovhpd xmm8, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 9, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x4b, 0x08}},  // vmovhpd xmm9, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 10, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x53, 0x08}},  // vmovhpd xmm10, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 11, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x5b, 0x08}},  // vmovhpd xmm11, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 12, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x63, 0x08}},  // vmovhpd xmm12, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 13, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x6b, 0x08}},  // vmovhpd xmm13, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 14, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x73, 0x08}},  // vmovhpd xmm14, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 15, 0, 3, 255, 1, 8, 10, 5, {0xc5, 0x29, 0x16, 0x7b, 0x08}},  // vmovhpd xmm15, xmm10, qword ptr [rbx + 8]
    {Form::ThreeLoad, 10, 2, 0, 0, 255, 1, 0, 10, 4, {0xc5, 0xa9, 0x16, 0x10}},  // vmovhpd xmm2, xmm10, qword ptr [rax]
    {Form::ThreeLoad, 10, 2, 0, 4, 255, 1, 8, 10, 6, {0xc5, 0xa9, 0x16, 0x54, 0x24, 0x08}},  // vmovhpd xmm2, xmm10, qword ptr [rsp + 8]
    {Form::ThreeLoad, 10, 2, 0, 13, 255, 1, 0, 10, 6, {0xc4, 0xc1, 0x29, 0x16, 0x55, 0x00}},  // vmovhpd xmm2, xmm10, qword ptr [r13]
    {Form::ThreeLoad, 10, 2, 0, 12, 9, 8, -4096, 10, 10, {0xc4, 0x81, 0x29, 0x16, 0x94, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovhpd xmm2, xmm10, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 10, 2, 0, 5, 255, 1, 74565, 10, 8, {0xc5, 0xa9, 0x16, 0x95, 0x45, 0x23, 0x01, 0x00}},  // vmovhpd xmm2, xmm10, qword ptr [rbp + 74565]
    {Form::ThreeLoad, 10, 9, 0, 0, 255, 1, 0, 10, 4, {0xc5, 0x29, 0x16, 0x08}},  // vmovhpd xmm9, xmm10, qword ptr [rax]
    {Form::ThreeLoad, 10, 9, 0, 4, 255, 1, 8, 10, 6, {0xc5, 0x29, 0x16, 0x4c, 0x24, 0x08}},  // vmovhpd xmm9, xmm10, qword ptr [rsp + 8]
    {Form::ThreeLoad, 10, 9, 0, 13, 255, 1, 0, 10, 6, {0xc4, 0x41, 0x29, 0x16, 0x4d, 0x00}},  // vmovhpd xmm9, xmm10, qword ptr [r13]
    {Form::ThreeLoad, 10, 9, 0, 12, 9, 8, -4096, 10, 10, {0xc4, 0x01, 0x29, 0x16, 0x8c, 0xcc, 0x00, 0xf0, 0xff, 0xff}},  // vmovhpd xmm9, xmm10, qword ptr [r12 + r9*8 - 4096]
    {Form::ThreeLoad, 10, 9, 0, 5, 255, 1, 74565, 10, 8, {0xc5, 0x29, 0x16, 0x8d, 0x45, 0x23, 0x01, 0x00}},  // vmovhpd xmm9, xmm10, qword ptr [rbp + 74565]
    {Form::Cqo, 0, 0, 0, 255, 255, 1, 0, 0, 2, {0x48, 0x99}},  // cqo
    {Form::Ret, 0, 0, 0, 255, 255, 1, 0, 0, 1, {0xc3}},  // ret
    {Form::Ud2, 0, 0, 0, 255, 255, 1, 0, 0, 2, {0x0f, 0x0b}},  // ud2
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 1, 1, {0x90}},  // .nops 1, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 2, 2, {0x66, 0x90}},  // .nops 2, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 3, 3, {0x0f, 0x1f, 0x00}},  // .nops 3, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 4, 4, {0x0f, 0x1f, 0x40, 0x00}},  // .nops 4, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 5, 5, {0x0f, 0x1f, 0x44, 0x00, 0x00}},  // .nops 5, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 6, 6, {0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00}},  // .nops 6, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 7, 7, {0x0f, 0x1f, 0x80, 0x00, 0x00, 0x00, 0x00}},  // .nops 7, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 8, 8, {0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}},  // .nops 8, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 9, 9, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}},  // .nops 9, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 10, 10, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x90}},  // .nops 10, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 11, 11, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x90}},  // .nops 11, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 12, 12, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x00}},  // .nops 12, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 13, 13, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x40, 0x00}},  // .nops 13, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 14, 14, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x1f, 0x44, 0x00, 0x00}},  // .nops 14, 9
    {Form::Nop, 0, 0, 0, 255, 255, 1, 0, 15, 15, {0x66, 0x0f, 0x1f, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0f, 0x1f, 0x44, 0x00, 0x00}},  // .nops 15, 9
};

}  // namespace ww::native::x64::forms
