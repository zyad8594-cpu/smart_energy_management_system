<?php
require_once 'config.php';

if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    echo json_encode(["error" => "الطريقة غير مسموحة"]);
    exit();
}

$data = json_decode(file_get_contents("php://input"), true);

if (!isset($data['meter_id'], $data['voltage'], $data['current'], $data['energy'])) {
    http_response_code(400);
    echo json_encode(["error" => "بيانات غير كافية"]);
    exit();
}

$conn = getDBConnection();

try {
    $conn->beginTransaction();
    
    // استخراج البيانات
    $meter_id = $data['meter_id'];
    $voltage = floatval($data['voltage']);
    $current = floatval($data['current']);
    $energy = floatval($data['energy']);
    $temperature = isset($data['temperature']) ? floatval($data['temperature']) : null;
    $timestamp = isset($data['timestamp']) ? $data['timestamp'] : date('Y-m-d H:i:s');
    
    // حساب القيم الكهربائية
    $active_power = $voltage * $current; // الواط
    $apparent_power = $active_power; // يمكن تعديله حسب معامل القدرة
    $power_factor = 0.95; // قيمة افتراضية
    $frequency = 50.0; // قيمة افتراضية
    
    // 1. حفظ القراءة
    $stmt = $conn->prepare("
        INSERT INTO energy_readings 
        (meter_id, timestamp, voltage, current, active_power, apparent_power, 
         power_factor, frequency, energy_kwh, temperature, reading_interval) 
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'instant')
    ");
    
    $stmt->execute([
        $meter_id, $timestamp, $voltage, $current, $active_power, 
        $apparent_power, $power_factor, $frequency, $energy, $temperature
    ]);
    
    // 2. التحقق من الحدود
    $stmt = $conn->prepare("
        SELECT m.max_current_limit, m.max_power_limit, m.relay_status, u.user_id 
        FROM meters m 
        JOIN users u ON m.user_id = u.user_id 
        WHERE m.meter_id = ?
    ");
    $stmt->execute([$meter_id]);
    $meter_info = $stmt->fetch();
    
    if ($meter_info) {
        $alerts = [];
        
        // تحقق من تجاوز التيار
        if ($current > $meter_info['max_current_limit']) {
            $alert_msg = "تجاوز حد التيار المسموح: {$current}A > {$meter_info['max_current_limit']}A";
            $alerts[] = [
                'type' => 'over_current',
                'level' => 'danger',
                'message' => $alert_msg
            ];
            
            // إرسال أمر فصل التيار إذا تجاوز الحد
            if ($meter_info['relay_status'] == 'ON') {
                $cmd_stmt = $conn->prepare("
                    INSERT INTO control_commands 
                    (meter_id, command_type, command_value, execution_status) 
                    VALUES (?, 'RELAY_OFF', 'فصل تلقائي بسبب تجاوز التيار', 'pending')
                ");
                $cmd_stmt->execute([$meter_id]);
            }
        }
        
        // تحقق من تجاوز الطاقة
        if ($active_power > $meter_info['max_power_limit']) {
            $alert_msg = "تجاوز حد الطاقة المسموح: {$active_power}W > {$meter_info['max_power_limit']}W";
            $alerts[] = [
                'type' => 'over_power',
                'level' => 'danger',
                'message' => $alert_msg
            ];
        }
        
        // حفظ التنبيهات
        foreach ($alerts as $alert) {
            $alert_stmt = $conn->prepare("
                INSERT INTO alerts 
                (user_id, meter_id, alert_type, alert_message, alert_level, 
                 reading_value, threshold_value) 
                VALUES (?, ?, ?, ?, ?, ?, ?)
            ");
            
            $alert_stmt->execute([
                $meter_info['user_id'],
                $meter_id,
                $alert['type'],
                $alert['message'],
                $alert['level'],
                $current,
                $meter_info['max_current_limit']
            ]);
        }
    }
    
    // 3. التحقق من وجود أوامر تحكم معلقة
    $stmt = $conn->prepare("
        SELECT command_id, command_type, command_value 
        FROM control_commands 
        WHERE meter_id = ? AND execution_status = 'pending'
    ");
    $stmt->execute([$meter_id]);
    $pending_commands = $stmt->fetchAll();
    
    $conn->commit();
    
    // الرد مع الأوامر المعلقة
    echo json_encode([
        "success" => true,
        "message" => "تم حفظ القراءة بنجاح",
        "pending_commands" => $pending_commands,
        "timestamp" => $timestamp
    ]);
    
} catch (PDOException $e) {
    $conn->rollBack();
    http_response_code(500);
    echo json_encode(["error" => "خطأ في قاعدة البيانات: " . $e->getMessage()]);
}
?>