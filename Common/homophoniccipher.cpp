#include "homophoniccipher.h"

#include <QRandomGenerator>

int HomophonicCipher::charToIndex(char character)
{
    if (character >= 'A' && character <= 'Z')
    {
        return character - 'A';
    }

    if (character >= 'a' && character <= 'z')
    {
        return 26 + character - 'a';
    }

    return -1;
}

char HomophonicCipher::indexToChar(int index)
{
    if (index >= 0 && index < 26)
    {
        return static_cast<char>('A' + index);
    }

    if (index >= 26 && index < ALPHABET_SIZE)
    {
        return static_cast<char>('a' + index - 26);
    }

    return '\0';
}

bool HomophonicCipher::isValidPlaintext(
    const QByteArray& input)
{
    for (char character : input)
    {
        if (charToIndex(character) < 0)
        {
            return false;
        }
    }

    return true;
}

bool HomophonicCipher::encrypt(
    const QByteArray& input,
    QByteArray& output)
{
    QByteArray result;
    result.reserve(input.size());

    for (char character : input)
    {
        const int index = charToIndex(character);

        if (index < 0)
        {
            output.clear();
            return false;
        }

        const int randomIndex =
            QRandomGenerator::global()->bounded(
                HOMOPHONES_PER_CHAR);

        const int code =
            index + 1 + ALPHABET_SIZE * randomIndex;

        result.append(static_cast<char>(code));
    }

    output = result;
    return true;
}

bool HomophonicCipher::decrypt(
    const QByteArray& input,
    QByteArray& output)
{
    QByteArray result;
    result.reserve(input.size());

    for (char character : input)
    {
        const int code =
            static_cast<unsigned char>(character);

        if (code < 1 || code > MAX_CODE)
        {
            output.clear();
            return false;
        }

        const int index =
            (code - 1) % ALPHABET_SIZE;

        result.append(indexToChar(index));
    }

    output = result;
    return true;
}