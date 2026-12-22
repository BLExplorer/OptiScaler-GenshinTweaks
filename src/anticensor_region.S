// SPDX-License-Identifier: AGPL-3.0-or-later
// Port of FufuLauncher.UnlockerIsland AntiCensor/AssetRegion.asm (MASM -> GNU as, Intel syntax).
//
// Hooked at the CN asset-index comparison:
//     cmp [rip + AssetRegion.OS], ecx
// Registers on entry (native 7.3 ReadAssetInfoMap_B):
//     R14  = asset path hash currently looked up
//     EBP  = current bundle id, R13D = candidate bundle id
//     ECX  = asset region (0 = OS/international, 1 = CN)
// When the toggle is active and the hash belongs to a censored costume asset,
// the comparison is forced to pick the international (uncensored) bundle.

    .intel_syntax noprefix

    .section .rdata,"dr"
    .p2align 3
CostumeAssets:
    .quad 0x085B867189B3901A3  // UI_AvatarIcon_Qin
    .quad 0x0DCF22DA5DE22EAD7  // UI_AvatarIcon_Qin_Card
    .quad 0x08D6BD2C0C207A307  // UI_AvatarIcon_Qin_Circle
    .quad 0x0C163CA3CF18DFC15  // Avatar_Lady_Sword_Qin
    .quad 0x0982F6A1734D05A8F  // Avatar_Lady_Sword_Qin_Edit
    .quad 0x019EE2BC0F60F042D  // Avatar_Lady_Sword_Qin_Kanban
    .quad 0x014CB06A82D918EF0  // Avatar_Lady_Sword_Qin_Kanban_Edit
    .quad 0x0E87B4AE7B0CB2961  // Avatar_Lady_Sword_Qin_Manekin
    .quad 0x0A57CEA9CCECF2296  // Avatar_Lady_Sword_Qin_Remote
    .quad 0x0AD3D81DEF51B4749  // NPC_Avatar_Lady_Sword_Qin
    .quad 0x02BB46CB9359AB870  // NPC_Avatar_Lady_Sword_Qin_Edit
    .quad 0x03287100986CF3885  // NPC_Homeworld_Avatar_Lady_Sword_Qin
    .quad 0x043D78DE524805695  // NPC_Homeworld_Avatar_Lady_Sword_Qin_Edit
    .quad 0x0F1DF6B82E3FFBED4  // Avatar_Lady_Sword_Qin_Model_Body
    .quad 0x06E12CF44AB6C6FF5  // Avatar_Lady_Sword_Qin_Model_Face
    .quad 0x024AB19F41F643586  // Avatar_Lady_Sword_Qin_Model_Face_Eye
    .quad 0x0FB373680E8A32C66  // UI_AvatarIcon_Side_Qin
    .quad 0x0143D9AC5A790BB26  // UI_Gacha_AvatarIcon_Qin
    .quad 0x0B003C31BA64FC667  // UI_Gacha_AvatarImg_Qin
    .quad 0x0BDA683F43F295895  // Avatar_Girl_Bow_Ambor
    .quad 0x064FF87018ACA036F  // Avatar_Girl_Bow_Ambor_Edit
    .quad 0x0620EE6854A797D45  // Avatar_Girl_Bow_Ambor_Manekin
    .quad 0x08F16A7BAF0603D6F  // Avatar_Girl_Bow_Ambor_Model_Body
    .quad 0x0C4AB550F4E93EF50  // Avatar_Girl_Bow_Ambor_Model_Face
    .quad 0x03B56D36AB0F97734  // Avatar_Girl_Bow_Ambor_Model_Face_Eye
    .quad 0x0097B9EEAF75B81D4  // UI_AvatarIcon_Side_Ambor
    .quad 0x0E8C079120E3F24A4  // UI_Gacha_AvatarImg_Ambor
    .quad 0x0E7BF47AF0121B5F6  // UI_AvatarIcon_Ambor
    .quad 0x0158DB98E9B8F3DAF  // UI_AvatarIcon_Ambor_Card
    .quad 0x02C1D687AE0AC0BE2  // UI_AvatarIcon_Ambor_Circle
    .quad 0x0A56081AE3AE01AA8  // Avatar_Girl_Bow_Ambor_Kanban
    .quad 0x0EED963793B179D84  // Avatar_Girl_Bow_Ambor_Kanban_Edit
    .quad 0x084B9DFF5411BFDA5  // Avatar_Girl_Bow_Ambor_Remote
    .quad 0x07E999FDC86B491EE  // NPC_Avatar_Girl_Bow_Ambor
    .quad 0x0D5CEFFD774380F19  // NPC_Avatar_Girl_Bow_Ambor_Edit
    .quad 0x036C14C5E79340339  // NPC_Homeworld_Avatar_Girl_Bow_Ambor
    .quad 0x0DFACFC8C7E17B628  // NPC_Homeworld_Avatar_Girl_Bow_Ambor_Edit
    .quad 0x0033A68B6D6B55ED5  // UI_Gacha_AvatarIcon_Ambor
    .quad 0x06B6B0AD28609B0E6  // UI_AvatarIcon_Mona
    .quad 0x0635D334297D8A4F8  // UI_AvatarIcon_Mona_Card
    .quad 0x0B3EB98E73CD00F63  // UI_AvatarIcon_Mona_Circle
    .quad 0x0EBACB8FBE8F4A0D5  // Avatar_Girl_Catalyst_Mona
    .quad 0x0DAADAA9D621B9CAC  // Avatar_Girl_Catalyst_Mona_Edit
    .quad 0x0925F39E4E799FEAB  // Avatar_Girl_Catalyst_Mona_Kanban
    .quad 0x0AD1F60C0BEBB383F  // Avatar_Girl_Catalyst_Mona_Kanban_Edit
    .quad 0x05637D70956527E49  // Avatar_Girl_Catalyst_Mona_Manekin
    .quad 0x0DCF9573EA9A58FD7  // Avatar_Girl_Catalyst_Mona_Remote
    .quad 0x0D5F630DDB3E67B91  // NPC_Avatar_Girl_Catalyst_Mona
    .quad 0x0D0E5D223982333AD  // NPC_Avatar_Girl_Catalyst_Mona_Edit
    .quad 0x0CEE758378ACE63D9  // NPC_Homeworld_Avatar_Girl_Catalyst_Mona
    .quad 0x0C42095ADAE09DB3E  // NPC_Homeworld_Avatar_Girl_Catalyst_Mona_Edit
    .quad 0x0903D86FF283D25C8  // Avatar_Girl_Catalyst_Mona_Model_Body
    .quad 0x00BA416E3D8474A42  // Avatar_Girl_Catalyst_Mona_Model_Face
    .quad 0x0087343EBAB64B69A  // Avatar_Girl_Catalyst_Mona_Model_Face_Eye
    .quad 0x02F2ECE07DD9542C3  // UI_AvatarIcon_Side_Mona
    .quad 0x00FFE4B2E75EDEB96  // UI_Gacha_AvatarIcon_Mona
    .quad 0x070F061AC694BB293  // UI_Gacha_AvatarImg_Mona
    .quad 0x0238F6F7854BFBD69  // UI_AvatarIcon_Rosaria
    .quad 0x05A6B0DC02B73CDF9  // UI_AvatarIcon_Rosaria_Card
    .quad 0x0596FFF533342052D  // UI_AvatarIcon_Rosaria_Circle
    .quad 0x08A461F04442D24DD  // Avatar_Lady_Pole_Rosaria
    .quad 0x0F2145EBB5D7DC73E  // Avatar_Lady_Pole_Rosaria_Edit
    .quad 0x02783633CA1723781  // Avatar_Lady_Pole_Rosaria_Kanban
    .quad 0x0164C168C35EA2E6D  // Avatar_Lady_Pole_Rosaria_Kanban_Edit
    .quad 0x044F667266101C117  // Avatar_Lady_Pole_Rosaria_Manekin
    .quad 0x0016B2219C554B5EB  // Avatar_Lady_Pole_Rosaria_Remote
    .quad 0x041F28DF079507D61  // NPC_Avatar_Lady_Pole_Rosaria
    .quad 0x0D1625B3345113A22  // NPC_Avatar_Lady_Pole_Rosaria_Edit
    .quad 0x02CC1756FB5CB8D4F  // NPC_Homeworld_Avatar_Lady_Pole_Rosaria
    .quad 0x03EB8516DAC155D40  // NPC_Homeworld_Avatar_Lady_Pole_Rosaria_Edit
    .quad 0x0DFB7215BE3221F4C  // Avatar_Lady_Pole_Rosaria_Model_Body
    .quad 0x03E41A73184DA2697  // Avatar_Lady_Pole_Rosaria_Model_Face
    .quad 0x04B37069E66798BE1  // Avatar_Lady_Pole_Rosaria_Model_Face_Eye
    .quad 0x027C51B5E4D28CAF5  // UI_AvatarIcon_Side_Rosaria
    .quad 0x0A24924D875692BCC  // UI_Gacha_AvatarIcon_Rosaria
    .quad 0x0EB6C6FA9293A2074  // UI_Gacha_AvatarImg_Rosaria
CostumeAssetsEnd:

    .text
    .globl AntiCensorCompareRegion
    .p2align 4
AntiCensorCompareRegion:
    // Plugin toggle off: run the native comparison unchanged.
    cmp byte ptr [rip + g_AntiCensorActive], 0
    je nativeComparison

    // Mirrors the native early exits: same bundle already selected, or region > 1.
    cmp ebp, r13d
    je nativeComparison
    cmp ecx, 1
    ja nativeComparison

    lea r10, [rip + CostumeAssets]
    lea r11, [rip + CostumeAssetsEnd]
compareAsset:
    cmp qword ptr [r10], r14
    je preferInternational
    add r10, 8
    cmp r10, r11
    jne compareAsset

nativeComparison:
    jmp qword ptr [rip + AntiCensorOriginalComparison]

preferInternational:
    // AssetRegion.OS is zero. The native JE uses the ZF from this test.
    test ecx, ecx
    jmp qword ptr [rip + AntiCensorSelectBundle]
