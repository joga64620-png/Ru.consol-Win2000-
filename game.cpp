#include <iostream>
#include <cstdlib>
#include <ctime>

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    int secret = std::rand() % 100 + 1;
    int guess = 0;
    int attempts = 0;

    std::cout << "=== Игра «Угадай число» ===\n";
    std::cout << "Я загадал число от 1 до 100. Попробуй угадать!\n\n";

    do {
        std::cout << "Введите ваше число: ";
        std::cin >> guess;
        attempts++;

        if (guess < secret) {
            std::cout << "Слишком маленькое! Попробуй ещё.\n";
        } else if (guess > secret) {
            std::cout << "Слишком большое! Попробуй ещё.\n";
        } else {
            std::cout << "\nПоздравляю! Вы угадали число " << secret
                      << " за " << attempts << " попыток.\n";
        }
    } while (guess != secret);

    return 0;
}


