#ifndef HOMOPHONICCIPHER_H
#define HOMOPHONICCIPHER_H

#include <QByteArray>

class HomophonicCipher
{
public:
    static bool encrypt(const QByteArray& input,
                        QByteArray& output);

    static bool decrypt(const QByteArray& input,
                        QByteArray& output);

    static bool isValidPlaintext(const QByteArray& input);

private:
    static int charToIndex(char character);
    static char indexToChar(int index);

    static constexpr int ALPHABET_SIZE = 52;
    static constexpr int HOMOPHONES_PER_CHAR = 3;
    static constexpr int MAX_CODE = 156;
};

#endif // HOMOPHONICCIPHER_H