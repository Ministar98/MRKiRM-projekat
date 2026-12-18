#include <QtTest>
#include <QSet>

#include "homophoniccipher.h"

class HomophonicCipherTests : public QObject
{
    Q_OBJECT

private slots:
    void testRoundTrip();
    void testAllLetters();
    void testAllCodes();
    void testRandomSelection();
    void testSizePreservation();
    void testInvalidPlaintext();
    void testInvalidCiphertext();
    void testEmptyInput();
    void testLargeInput();
    void testPlaintextValidation();
};

void HomophonicCipherTests::testRoundTrip()
{
    const QByteArray original = "HelloFastDownloader";

    QByteArray encrypted;
    QByteArray decrypted;

    QVERIFY(HomophonicCipher::encrypt(
        original, encrypted));

    QVERIFY(HomophonicCipher::decrypt(
        encrypted, decrypted));

    QCOMPARE(decrypted, original);
}

void HomophonicCipherTests::testAllLetters()
{
    const QByteArray alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    for (char letter : alphabet)
    {
        const QByteArray original(1, letter);

        QByteArray encrypted;
        QByteArray decrypted;

        QVERIFY(HomophonicCipher::encrypt(
            original, encrypted));

        QVERIFY(HomophonicCipher::decrypt(
            encrypted, decrypted));

        QCOMPARE(decrypted, original);
    }
}

void HomophonicCipherTests::testAllCodes()
{
    const QByteArray alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    for (int i = 0; i < 52; ++i)
    {
        for (int k = 0; k < 3; ++k)
        {
            const int code = i + 1 + 52 * k;

            const QByteArray encrypted(
                1, static_cast<char>(code));

            QByteArray decrypted;

            QVERIFY(HomophonicCipher::decrypt(
                encrypted, decrypted));

            QCOMPARE(decrypted,
                     QByteArray(1, alphabet.at(i)));
        }
    }
}

void HomophonicCipherTests::testRandomSelection()
{
    const QByteArray alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    for (int i = 0; i < alphabet.size(); ++i)
    {
        const QByteArray original(
            1000, alphabet.at(i));

        QByteArray encrypted;

        QVERIFY(HomophonicCipher::encrypt(
            original, encrypted));

        QSet<int> observedCodes;

        for (char character : encrypted)
        {
            const int code =
                static_cast<unsigned char>(character);

            QVERIFY(code == i + 1 ||
                    code == i + 53 ||
                    code == i + 105);

            observedCodes.insert(code);
        }

        QCOMPARE(observedCodes.size(), 3);
    }
}

void HomophonicCipherTests::testSizePreservation()
{
    const QByteArray original(4096, 'X');

    QByteArray encrypted;
    QByteArray decrypted;

    QVERIFY(HomophonicCipher::encrypt(
        original, encrypted));

    QCOMPARE(encrypted.size(), original.size());

    QVERIFY(HomophonicCipher::decrypt(
        encrypted, decrypted));

    QCOMPARE(decrypted.size(), original.size());
    QCOMPARE(decrypted, original);
}

void HomophonicCipherTests::testInvalidPlaintext()
{
    for (int value = 0; value <= 255; ++value)
    {
        const bool valid =
            (value >= 'A' && value <= 'Z') ||
            (value >= 'a' && value <= 'z');

        if (valid)
        {
            continue;
        }

        QByteArray input("Valid");
        input.append(static_cast<char>(value));

        QByteArray output("PreviousData");

        QVERIFY(!HomophonicCipher::encrypt(
            input, output));

        QVERIFY(output.isEmpty());
    }
}

void HomophonicCipherTests::testInvalidCiphertext()
{
    for (int code = 0; code <= 255; ++code)
    {
        if (code >= 1 && code <= 156)
        {
            continue;
        }

        QByteArray input(1, static_cast<char>(1));
        input.append(static_cast<char>(code));

        QByteArray output("PreviousData");

        QVERIFY(!HomophonicCipher::decrypt(
            input, output));

        QVERIFY(output.isEmpty());
    }
}

void HomophonicCipherTests::testEmptyInput()
{
    const QByteArray original;

    QByteArray encrypted("PreviousData");
    QByteArray decrypted("PreviousData");

    QVERIFY(HomophonicCipher::encrypt(
        original, encrypted));

    QVERIFY(encrypted.isEmpty());

    QVERIFY(HomophonicCipher::decrypt(
        encrypted, decrypted));

    QVERIFY(decrypted.isEmpty());
}

void HomophonicCipherTests::testLargeInput()
{
    const QByteArray alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    const int size = 1024 * 1024;

    QByteArray original;
    original.reserve(size);

    for (int i = 0; i < size; ++i)
    {
        original.append(
            alphabet.at(i % alphabet.size()));
    }

    QByteArray encrypted;
    QByteArray decrypted;

    QVERIFY(HomophonicCipher::encrypt(
        original, encrypted));

    QCOMPARE(encrypted.size(), size);

    QVERIFY(HomophonicCipher::decrypt(
        encrypted, decrypted));

    QCOMPARE(decrypted, original);
}

void HomophonicCipherTests::testPlaintextValidation()
{
    QVERIFY(HomophonicCipher::isValidPlaintext(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"));

    QVERIFY(HomophonicCipher::isValidPlaintext(
        QByteArray()));

    QVERIFY(!HomophonicCipher::isValidPlaintext(
        "Hello World"));

    QVERIFY(!HomophonicCipher::isValidPlaintext(
        "Hello123"));

    QVERIFY(!HomophonicCipher::isValidPlaintext(
        "Hello!"));
}

QTEST_GUILESS_MAIN(HomophonicCipherTests)

#include "tst_homophoniccipher.moc"