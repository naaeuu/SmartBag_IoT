<?php
header("Content-Type: application/json");

if (!isset($_GET['command']) || !isset($_GET['value'])) {
    echo json_encode(["error" => "Missing parameters"]);
    exit;
}

$command = $_GET['command'];
$value = $_GET['value'];
$esp_ip = "10.34.250.69"; // ← GANTI SESUAI IP ESP32

$url = "http://$esp_ip/control?$command=$value";
@file_get_contents($url);

echo json_encode(["status" => "success"]);
?>