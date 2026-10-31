#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/config/fileread.h"
#include "game/items/ItemTable.h"
#include "game/items/sinItem.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
void Require(bool ok, const std::string &message)
{
    if (!ok) throw std::runtime_error(message);
}

// cp949 spellings of the Korean keys and of a Korean name and line.
const std::string kName = "\x2a\xc0\xcc\xb8\xa7";
const std::string kDialog = "\x2a\xb4\xeb\xc8\xad";
const std::string kLink = "\x2a\xbf\xac\xb0\xe1\xc6\xc4\xc0\xcf";
const std::string kKoreanName = "\xb0\xed\xba\xed\xb8\xb0";
const std::string kKoreanLine = "\xbe\xc8\xb3\xe7";

void Write(const std::filesystem::path &path, const std::string &text)
{
    std::ofstream file(path, std::ios::binary);
    file << text;
    Require(static_cast<bool>(file), "cannot write " + path.string());
}

struct Decoded
{
    smCHAR_INFO character{};
    std::unique_ptr<smCHAR_MONSTER_INFO> monster = std::make_unique<smCHAR_MONSTER_INFO>();
    char dialog[256]{};
};

void Decode(const std::filesystem::path &path, Decoded &out)
{
    std::string file = path.string();
    Require(file.size() < 64, "the decoder's path buffer is 64 bytes: " + file);
    Require(smCharDecode(file.data(), &out.character, out.monster.get(), out.dialog) != 0, "decode failed: " + file);
}
} // namespace

// The English server files name monsters with *Name and NPCs with *E_NAME and
// *E_CHAT in their linked name files: an English build takes them over the
// Korean name and dialog keys, *E_NAME over *Name. *B_NAME and *B_CHAT are the
// Brazilian keys and empty names never replace one.
int RunActorNameTests()
{
    // Relative to the working directory: the decoder's path buffer is short.
    const std::filesystem::path directory = "pt-names";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory / "name");
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{directory};

    Write(directory / "m.inf", kName + "\t\"" + kKoreanName + "\"\n*Name\t\" Goblin \"\n");
    Decoded monster;
    Decode(directory / "m.inf", monster);
    Require(std::string(monster.character.szName) == kKoreanName,
        "the Korean name no longer keys the monster tables");
    Require(std::string(monster.monster->szName) == " Goblin ", "the monster's *Name was not taken as its English name");

    Write(directory / "e.inf", "*E_NAME\t\"Hobgoblin\"\n*Name\t\"Goblin\"\n*B_NAME\t\"Duende\"\n");
    Decoded ranked;
    Decode(directory / "e.inf", ranked);
    Require(std::string(ranked.monster->szName) == "Hobgoblin", "*E_NAME does not take precedence");

    Write(directory / "b.inf", kName + "\t\"" + kKoreanName + "\"\n*B_NAME\t\"Duende\"\n");
    Decoded brazilian;
    Decode(directory / "b.inf", brazilian);
    Require(brazilian.monster->szName[0] == 0, "the Brazilian *B_NAME was taken as the English name");

    // The NPC files carry placeholder or empty *Name lines; the linked *E_NAME wins.
    Write(directory / "n.npc", kName + "\t\"" + kKoreanName + "\"\n*Name\t\"\"\n" + kDialog + "\t\"" + kKoreanLine +
        "\"\n" + kDialog + "\t\"" + kKoreanLine + "\"\n" + kLink + "\t\"name\\n.zhoon\"\n");
    Write(directory / "name" / "n.zhoon", "*E_NAME\t\"Blacksmith Gus\"\n*E_CHAT\t\"What do you need?\"\n"
        "*B_CHAT\t\"Bem-vindo.\"\n*E_CHAT\t\"Welcome.\"\n");
    Decoded npc;
    Decode(directory / "n.npc", npc);
    Require(std::string(npc.monster->szName) == "Blacksmith Gus", "the NPC's linked *E_NAME was not taken");
    Require(npc.monster->NpcMsgCount == 2 && std::strcmp(npc.monster->lpNpcMessage[0], "What do you need?") == 0 &&
        std::strcmp(npc.monster->lpNpcMessage[1], "Welcome.") == 0,
        "the NPC's English lines did not replace the Korean ones");

    Write(directory / "p.npc", kName + "\t\"" + kKoreanName + "\"\n*Name\t\"Abaranbo\"\n" + kLink +
        "\t\"name\\p.zhoon\"\n");
    Write(directory / "name" / "p.zhoon", "*E_NAME\t\"Blacksmith Goden\"\n");
    Decoded placeholder;
    Decode(directory / "p.npc", placeholder);
    Require(std::string(placeholder.monster->szName) == "Blacksmith Goden",
        "the NPC's placeholder *Name beat its linked *E_NAME");

    Write(directory / "z.npc", kName + "\t\"" + kKoreanName + "\"\n*Name\t\"\"\n");
    Decoded empty;
    Decode(directory / "z.npc", empty);
    Require(empty.monster->szName[0] == 0, "an empty *Name was taken as the English name");

    Write(directory / "k.npc", kName + "\t\"" + kKoreanName + "\"\n" + kDialog + "\t\"" + kKoreanLine + "\"\n");
    Decoded korean;
    Decode(directory / "k.npc", korean);
    Require(korean.monster->szName[0] == 0 && korean.monster->NpcMsgCount == 1,
        "an NPC without English text lost its Korean name or line");

    // Items: the linked name file's *E_NAME over *Name over the Korean name,
    // and English names longer than the item holds are cut, never overflow.
    const auto decodeItem = [](const std::filesystem::path &path) {
        auto definition = std::make_unique<sDEF_ITEMINFO>();
        std::string file = path.string();
        Require(DecodeItemInfo(file.data(), definition.get()) != 0, "item decode failed: " + file);
        return definition;
    };
    Write(directory / "WP104.txt", kName + "\t\"" + kKoreanName + "\"\n*Name\t\"Halberd\"\n*\xc4\xda\xb5\xe5\t\"WP104\"\n");
    Require(std::string(decodeItem(directory / "WP104.txt")->Item.ItemName) == "Halberd",
        "an item's *Name was not taken as its English name");
    Write(directory / "OR127.txt", kName + "\t\"Anel Fantasma\"\n*Name\t\"Anel Fantasma\"\n" + kLink +
        "\t\"name\\OR127.zhoon\"\n");
    Write(directory / "name" / "OR127.zhoon", "*J_NAME\t\"Anel Fantasma\"\n*E_NAME\t\"Phantom Ring\"\n");
    Require(std::string(decodeItem(directory / "OR127.txt")->Item.ItemName) == "Phantom Ring",
        "the linked *E_NAME does not take precedence");
    Write(directory / "CA646.txt", "*Name\t\"Female Military Uniform Robe(30Days)\"\n");
    const auto clipped = decodeItem(directory / "CA646.txt");
    Require(std::strlen(clipped->Item.ItemName) == sizeof(clipped->Item.ItemName) - 1 &&
        std::string(clipped->Item.ItemName) == "Female Military Uniform Robe(30",
        "a long English item name overflowed or was not cut");

    // Items created before the fix keep the signed Korean name; they show the
    // catalogue's English name for their code. English names stay as they are.
    char signedKorean[32] = {};
    std::memcpy(signedKorean, kKoreanName.data(), kKoreanName.size());
    char english[32] = "Phantom Ring";
    Require(std::string(Priston::Items::ItemDisplayName(sinWP1 | sin04, signedKorean)) == "Halberd",
        "a Korean item name did not show the catalogue's English name");
    Require(Priston::Items::ItemDisplayName(sinWP1 | sin04, english) == english &&
        Priston::Items::ItemDisplayName(0x7fffffff, signedKorean) == signedKorean,
        "an English or unknown item name was replaced");
    // A drop table longer than a monster holds keeps its first FALLITEM_MAX lines and writes nothing past them.
    const std::string kDrop = "\x2a\xbe\xc6\xc0\xcc\xc5\xdb";
    const std::string kNoDrop = "\xbe\xf8\xc0\xbd";
    std::string drops;
    for (int line = 0; line < FALLITEM_MAX + 30; ++line) drops += kDrop + "\t1\t" + kNoDrop + "\n";
    Write(directory / "d.inf", kName + "\t\"" + kKoreanName + "\"\n" + drops);
    Decoded heavy;
    Decode(directory / "d.inf", heavy);
    Require(heavy.monster->FallItemCount == FALLITEM_MAX, "a long drop table did not stop at FALLITEM_MAX lines");

    std::cout << "English actor names and NPC lines decoded\n";
    return 0;
}
