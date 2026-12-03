# Documentação Técnica de Formatos e Estruturas Reconstruídas — BO1 Zombies iOS (Fase 7)

Este documento registra as estruturas binárias, formatos de arquivos e invariantes de ABI reconstruídos ou baseados em especificações abertas/documentadas para o projeto independente **BO1 Zombies iOS** (`arm64-apple-ios`), mantendo separação estrita entre o que foi validado empiricamente no código deste repositório e o que permanece pendente de validação com arquivos originais fornecidos pelo usuário.

> **Aviso Legal e de Propriedade Intelectual:** Nenhum arquivo proprietário da Activision/Treyarch (`.ff`, `.iwd`, `.bik`, texturas, sons ou scripts compilados) foi incorporado a este repositório. Todos os testes de carga utilizam FastFiles sintéticos independentes.

---

## 1. Estratégia de ABI 32-bit em ARM64 (`LP64`)

O motor original de 2010 foi compilado para arquitetura ILP32 (ponteiros de 4 bytes). No iOS ARM64 (`LP64`, ponteiros de 8 bytes), testes empíricos realizados na Fase 2 comprovaram que:
1. `__ptr32` não é suportado no Clang iOS padrão e, com `-fms-extensions`, mantém `sizeof == 8`.
2. O kernel XNU reserva a faixa abaixo de 4 GB (`__PAGEZERO`), impedindo alocação fixa determinística em endereços `< 0x100000000`.

Para preservar o layout exato de memória sem depender de ponteiros nativos de 32 bits, todas as estruturas internas do motor utilizam **`ArenaPtr<T>`** e **`RelPtr32<T>`** (`include/bo1_ptr32.h`):
- Armazenam `uint32_t m_offset` (rigorosamente **4 bytes**).
- Resolvem endereços em tempo de execução via `g_engineArenaBase + m_offset`.
- Validados via `static_assert` tanto no host quanto em `clang++ -target arm64-apple-ios -ffreestanding` (`tests/test_macho_abi.cpp`).

---

## 2. Estruturas de Memória, Matemática e Entrada (`bo1_types.h`)

Todas as estruturas abaixo compilam com `#pragma pack(push, 4)`:

| Estrutura | Tamanho Verificado (`sizeof`) | Principais Campos e Offsets | Origem / Status |
| :--- | :--- | :--- | :--- |
| `cplane_s` | **20 bytes (`0x14`)** | `normal[3]` (`0x00`), `dist` (`0x0C`), `type` (`0x10`), `signbits` (`0x11`), `pad[2]` (`0x12`) | Padrão id Tech / KisakBlack — verificado por `static_assert` |
| `float44` | **64 bytes (`0x40`)** | União `m[4][4]` / `member[16]` | Padrão motor 32-bit — verificado por `static_assert` |
| `hunkHeader_t` | **16 bytes (`0x10`)** | `magic` (`0x00`), `size` (`0x04`), `ArenaPtr<const char> name` (`0x08`), `dummy` (`0x0C`) | Reconstruído com `ArenaPtr` — verificado por `static_assert` |
| `hunkUsed_t` | **8 bytes (`0x08`)** | `permanent` (`0x00`), `temp` (`0x04`) | Reconstruído — verificado por `static_assert` |
| `fileData_s` | **12 bytes (`0x0C`)** | `ArenaPtr<void> data` (`0x00`), `ArenaPtr<fileData_s> next` (`0x04`), `type` (`0x08`), `name[1]` (`0x09`) | Reconstruído com `ArenaPtr` — verificado por `static_assert` |
| `AssetList` | **12 bytes (`0x0C`)** | `ArenaPtr<AssetList> next` (`0x00`), `ArenaPtr<void> asset` (`0x04`), `type` (`0x08`) | Reconstruído com `ArenaPtr` — verificado por `static_assert` |
| `usercmd_s` | **44 bytes (`0x2C`)** | `serverTime` (`0x00`), `buttons` (`0x04`), `angles[3]` (`0x08`), `forwardmove` (`0x14`), `rightmove` (`0x15`), `weapon` (`0x1A`), `remoteControlAngles[2]` (`0x24`) | Reconstruído — verificado por `static_assert` |
| `playerState_s` | **84 bytes (`0x54`)** | `commandTime` (`0x00`), `pm_type` (`0x04`), `origin[3]` (`0x14`), `velocity[3]` (`0x20`), `delta_angles[3]` (`0x3C`), `ArenaPtr<void> pViewmodel` (`0x4C`), `eFlags` (`0x50`) | Subconjunto representativo reconstruído — verificado por `static_assert` |

---

## 3. Estruturas de Entidades e Cliente — Fase 7 (`bo1_entity.h`)

Projetadas para alocar até `MAX_GENTITIES = 1024` e `MAX_CLIENTS = 4` diretamente dentro da Arena Hunk com referências cruzadas em 32 bits (`ArenaPtr`):

### 3.1 `gclient_s` (**192 bytes / `0xC0`**)
- `0x00`: `playerState_s ps` (84 bytes)
- `0x54`: `ping`, `score`, `total_score`, `kills`, `headshots`, `downs`, `revives`
- `0x70`: `perks_bitmask` (`PERK_JUGGERNOG`, `PERK_SPEED_COLA`, `PERK_QUICK_REVIVE`, `PERK_DOUBLE_TAP`)
- `0x74`: `active_weapon_slot`, `weapon_ids[4]`, `clip_ammo[4]`, `reserve_ammo[4]`
- `0xA8`: `reload_timer`, `is_reloading`, `fire_cooldown`, `buttons_prev`, `connected`
- `0xBC`: `ArenaPtr<gentity_s> self_ent` (4 bytes)

### 3.2 `gentity_s` (**136 bytes / `0x88`**)
- `0x00`: `number`, `eType` (`ET_PLAYER`, `ET_ZOMBIE`, `ET_BARRICADE`, `ET_DOOR_TRIGGER`, `ET_WEAPON_PICKUP`, `ET_PERK_MACHINE`, `ET_SPAWNER`, etc.), `flags`, `inuse`
- `0x10`: `origin[3]`, `angles[3]`, `mins[3]`, `maxs[3]`, `velocity[3]`
- `0x4C`: `health`, `max_health`, `team`, `zone_id`, `cost`
- `0x60`: `ai_state`, `ai_timer`, `move_speed`, `target_ent`, `next_think`
- `0x74`: `ArenaPtr<gclient_s> client` (`offsetof == 0x74`)
- `0x78`: `ArenaPtr<gentity_s> parent` (`offsetof == 0x78`)
- `0x7C`: `ArenaPtr<const char> classname`
- `0x80`: `ArenaPtr<const char> targetname`
- `0x84`: `ArenaPtr<void> model_asset`

---

## 4. Formatos FastFile Suportados (`bo1_fastfile.h`)

### 4.1 Variante Legada / Sintética `TAff` (`FastFileHeader` — **24 bytes**)
- `magic`: `0x54416666` (`"TAff"` / `0x54416675` `"TAfu"` — ordem interna sintética)
- `version`: `0x01A1` (`417`)
- `flags`, `asset_count`, `compressed_size`, `uncompressed_size`, seguidos de payload raw/zlib e CRC32 opcional.

### 4.2 Variante Black Ops 1 PC `IWff` (`IWffFileHeader` — **12 bytes**)
- `magic[8]` (`0x00..0x07`, ordem ASCII no arquivo): `"IWff0100"` (assinado) ou `"IWffu100"` (não assinado).
  - Os primeiros 4 bytes (`'I','W','f','f'` = `0x49 0x57 0x66 0x66`) correspondem a **`0x66665749`** quando lidos como `uint32_t` Little-Endian no ARM64.
- `version` (`0x08..0x0B`, `uint32_t` Little-Endian): **`473` (`0x01D9`)**, `453` (`0x01C5`), `454` (`0x01C6`) para builds BO1 (`T5`).
- Payload a partir de `0x0C`:
  - Em fluxos `IWffu100` (ou `IWff0100` sem cifra): fluxo zlib RFC 1950 contendo **`T5XFileHeader`** (`40 bytes`: `size`, `externalSize`, `blockSize[8]`) e **`T5XAssetListHeader`** (`24 bytes`: `stringCount`, `dependCount`, `assetCount`), além de entradas inline `T5_ASSET_TYPE_RAWFILE` (`0x24`).
  - Em arquivos de varejo PC/Plutonium assinados/cifrados (`IWff0100` cujo offset `0x0C` não inicia com cabeçalho zlib RFC 1950): o validador identifica corretamente `IWff0100 v%u` e retorna `FF_ERR_ENCRYPTED_OR_SIGNED` com diagnóstico explícito dos bytes em `0x0C`, sem falsificar compatibilidade.

### 4.3 `XAssetEntry` (**16 bytes**)
- `type` (`XAssetType`, 4 bytes): inclui `RAWFILE (15)`, `MATERIAL (5)`, `IMAGE (7)`, `STRINGTABLE (16)`, `MAP_ENTS (14)`, `CLIPMAP_SP (10)`, `GAMEWORLD_SP (12)`, `SOUND (8)`, etc.
- `ArenaPtr<const char> name` (4 bytes)
- `ArenaPtr<void> header` (4 bytes)
- `uint32_t data_size` (4 bytes)

### 4.4 Limites Honestos Sobre Compatibilidade de FastFiles Oficiais
- O carregador (`bo1_fastfile.cpp`) preserva integralmente a variante `"TAff"` (`417`) para FastFiles sintéticos e agora valida/carrega containers `"IWffu100"` / `"IWff0100"` não cifrados (`T5XFileHeader` + `T5XAssetListHeader` + `RawFile` `0x24`).
- Containers `IWff0100` de varejo protegidos com assinatura RSA / cifra Salsa20 (como `common.ff` e `common_zombie.ff` comerciais originais) e deserializadores binários completos de pools `XModel`/`GfxImage`/`ClipMap`/`Sound` do T5 não são decodificados pelo parser e exigem implementação/validação dedicada contra arquivos reais desprotegidos.
