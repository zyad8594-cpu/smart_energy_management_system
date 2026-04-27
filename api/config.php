<?php
header("Content-Type: application/json; charset=UTF-8");
header("Access-Control-Allow-Origin: *");
header("Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS");
header("Access-Control-Allow-Headers: Content-Type, Access-Control-Allow-Headers, Authorization, X-Requested-With");

date_default_timezone_set('Asia/Riyadh');

// إعدادات قاعدة البيانات
define('DB_HOST', 'localhost');
define('DB_NAME', 'energy_management');
define('DB_USER', 'energy_user');
define('DB_PASS', 'SecurePass123!');

// ثوابت النظام
define('MAX_CURRENT_LIMIT', 30.00);
define('MAX_POWER_LIMIT', 6600.00);
define('VOLTAGE_NOMINAL', 220.00);

// معالجة طلبات CORS
if ($_SERVER['REQUEST_METHOD'] == 'OPTIONS') {
    http_response_code(200);
    exit();
}

// إنشاء اتصال قاعدة البيانات
function getDBConnection() {
    try {
        $conn = new PDO(
            "mysql:host=" . DB_HOST . ";dbname=" . DB_NAME . ";charset=utf8mb4",
            DB_USER,
            DB_PASS,
            [
                PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION,
                PDO::ATTR_DEFAULT_FETCH_MODE => PDO::FETCH_ASSOC,
                PDO::ATTR_EMULATE_PREPARES => false
            ]
        );
        return $conn;
    } catch (PDOException $e) {
        http_response_code(500);
        echo json_encode(["error" => "فشل الاتصال بقاعدة البيانات: " . $e->getMessage()]);
        exit();
    }
}

// التحقق من التوكن (JWT مبسط)
function verifyToken() {
    $headers = apache_request_headers();
    if (!isset($headers['Authorization'])) {
        http_response_code(401);
        echo json_encode(["error" => "رمز التحقق مطلوب"]);
        exit();
    }
    
    $token = str_replace('Bearer ', '', $headers['Authorization']);
    // هنا يمكنك إضافة منطق التحقق من التوكن
    return $token;
}
?>