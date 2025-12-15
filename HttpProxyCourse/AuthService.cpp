#include "AuthService.h"
#include "DatabaseManager.h"
#include <QCryptographicHash>
#include <QByteArray>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

AuthService::AuthResult AuthService::login(const QString& login, const QString& password, User& user) {
    // Валидация входных данных
    if (login.trimmed().isEmpty() || password.isEmpty()) {
        return AuthResult::InvalidCredentials;
    }

    // Проверка подключения к БД
    DatabaseManager& dbManager = DatabaseManager::instance();
    if (!dbManager.isConnected()) {
        qCritical() << "Database not connected for authentication";
        return AuthResult::DatabaseError;
    }

    // Подготовка запроса для поиска пользователя
    QSqlQuery query(dbManager.database());
    query.prepare("SELECT id, login, pass_hash, full_name, role FROM users WHERE login = ?");
    query.addBindValue(login.trimmed());

    if (!query.exec()) {
        qCritical() << "Failed to execute login query:" << query.lastError().text();
        return AuthResult::DatabaseError;
    }

    if (!query.next()) {
        qDebug() << "User not found:" << login;
        return AuthResult::UserNotFound;
    }

    // Получение данных пользователя
    int userId = query.value("id").toInt();
    QString storedLogin = query.value("login").toString();
    QString storedHash = query.value("pass_hash").toString();
    QString fullName = query.value("full_name").toString();
    QString role = query.value("role").toString();

    // Проверка пароля
    QString inputHash = calculateSha256(password);
    if (inputHash != storedHash) {
        qDebug() << "Invalid password for user:" << login;
        return AuthResult::InvalidCredentials;
    }

    // Заполнение объекта пользователя
    user = User(userId, storedLogin, fullName, role);
    qDebug() << "User authenticated successfully:" << login << "(" << role << ")";
    
    return AuthResult::Success;
}

AuthService::RegisterResult AuthService::registerUser(const QString& login, const QString& password, 
                                                    const QString& fullName, const QString& role) {
    // Валидация входных данных
    if (login.trimmed().isEmpty() || password.isEmpty() || fullName.trimmed().isEmpty()) {
        return RegisterResult::InvalidInput;
    }

    // Проверка подключения к БД
    DatabaseManager& dbManager = DatabaseManager::instance();
    if (!dbManager.isConnected()) {
        qCritical() << "Database not connected for registration";
        return RegisterResult::DatabaseError;
    }

    // Проверка существования пользователя
    QSqlQuery checkQuery(dbManager.database());
    checkQuery.prepare("SELECT COUNT(*) FROM users WHERE login = ?");
    checkQuery.addBindValue(login.trimmed());

    if (!checkQuery.exec()) {
        qCritical() << "Failed to check user existence:" << checkQuery.lastError().text();
        return RegisterResult::DatabaseError;
    }

    if (checkQuery.next() && checkQuery.value(0).toInt() > 0) {
        qDebug() << "User already exists:" << login;
        return RegisterResult::UserExists;
    }

    // Создание нового пользователя
    QString passwordHash = calculateSha256(password);
    
    QSqlQuery insertQuery(dbManager.database());
    insertQuery.prepare("INSERT INTO users (login, pass_hash, full_name, role) VALUES (?, ?, ?, ?)");
    insertQuery.addBindValue(login.trimmed());
    insertQuery.addBindValue(passwordHash);
    insertQuery.addBindValue(fullName.trimmed());
    insertQuery.addBindValue(role);

    if (!insertQuery.exec()) {
        qCritical() << "Failed to register user:" << insertQuery.lastError().text();
        return RegisterResult::DatabaseError;
    }

    qDebug() << "User registered successfully:" << login << "(" << role << ")";
    return RegisterResult::Success;
}

bool AuthService::checkAdminPassword(const QString& password) {
    User user;
    AuthResult result = login("admin", password, user);
    return result == AuthResult::Success && user.isAdmin();
}

QString AuthService::calculateSha256(const QString& input) {
    QByteArray hashBytes = QCryptographicHash::hash(
        input.toUtf8(),
        QCryptographicHash::Sha256
    );
    return QString::fromLatin1(hashBytes.toHex());
}
