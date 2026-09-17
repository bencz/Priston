#include "presentation/ui/text/ChatTextLayout.h"

#include <stdexcept>

static void Require(bool condition)
{
    if (!condition)
        throw std::runtime_error("Chat text layout regression");
}

int main()
{
    const auto fixed = [](const char*, int count) { return count * 10; };
    const auto words = Priston::Ui::WrapChatText("Panzer: hello world", 90, 12, 63, fixed);
    Require(words.size() == 3);
    Require(words[0] == "Panzer:");
    Require(words[1] == "hello");
    Require(words[2] == "world");

    const auto longWord = Priston::Ui::WrapChatText("abcdefghijk", 40, 12, 63, fixed);
    Require(longWord.size() == 3);
    Require(longWord[0] == "abcd" && longWord[1] == "efgh" && longWord[2] == "ijk");

    const auto variable = [](const char* text, int count)
    {
        int width = 0;
        for (int i = 0; i < count; ++i)
            width += text[i] == 'W' ? 14 : 4;
        return width;
    };
    const auto proportional = Priston::Ui::WrapChatText("iiii WWWW", 28, 12, 63, variable);
    Require(proportional.size() == 3);
    Require(proportional[0] == "iiii");
    Require(proportional[1] == "WW" && proportional[2] == "WW");

    const auto breaks = Priston::Ui::WrapChatText("one\r\ntwo\nthree", 100, 12, 63, fixed);
    Require(breaks.size() == 3);
    Require(breaks[0] == "one" && breaks[1] == "two" && breaks[2] == "three");
    Require(Priston::Ui::WrapChatText("abc", 100, 0, 63, fixed).empty());
}
