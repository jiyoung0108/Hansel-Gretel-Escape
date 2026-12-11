
// =============================================
// WITCH'S BOX
// PC Game & UART Communication
// =============================================

let port = null;
let reader = null;
let writer = null;

let connected = false;
let connecting = false;
let sensorReady = false;

let receiveBuffer = "";
let currentStage = 0;

const PIXEL_COUNT = 16;
const ACTIVE_PIXELS = 12;

const DARK_THRESHOLD = 450;
const DISTANCE_MIN = 10;
const DISTANCE_MAX = 15;
const HOLD_TIME = 2000;

const $ = id => document.getElementById(id);

// =============================================
// 1. 게임 메시지
// =============================================

function showMessage(text, type = "") {

    $("message").textContent = text;
    $("message").className = "message";

    if (type) {
        $("message").classList.add(type);
    }
}

// =============================================
// 2. 연결 상태 및 버튼 관리
// =============================================

function updateConnection() {

    $("connectionStatus").textContent =
        connected ? "Arduino 연결 완료" : "연결되지 않음";

    $("connectionStatus").classList.toggle(
        "connected", connected
    );

    $("connectBtn").textContent =
        connected ? "연결 해제" : "Arduino 연결";

    $("connectBtn").disabled = connecting;

    $("startBtn").disabled =
        !connected || !sensorReady || currentStage !== 0;

    $("resetBtn").disabled = !connected;
    $("restartBtn").disabled = !connected;
}

// =============================================
// 3. 게임 화면 전환
// =============================================

function showStage(stage) {

    const screens = [
        "idle",
        "stage1",
        "stage2",
        "stage3",
        "success"
    ];

    if (stage < 0 || stage > 4) {
        return;
    }

    if (stage !== currentStage) {

        document.querySelectorAll(".screen")
            .forEach(screen => {
                screen.classList.remove("active");
            });

        $(screens[stage]).classList.add("active");
    }

    currentStage = stage;

    for (let i = 1; i <= 4; i++) {

        const step = $("step" + i);

        step.classList.toggle(
            "current",
            i === stage && stage !== 4
        );

        step.classList.toggle(
            "cleared",
            i < stage || stage === 4
        );
    }

    updateConnection();
}

// =============================================
// 4. NeoPixel 화면 생성
// =============================================

function createMagicCircle() {

    for (let i = 0; i < PIXEL_COUNT; i++) {

        const pixel = document.createElement("div");

        pixel.id = "pixel" + i;
        pixel.className = "pixel";

        if (i >= ACTIVE_PIXELS) {
            pixel.classList.add("inactive");
        }

        const angle =
            (i / PIXEL_COUNT) * Math.PI * 2;

        const x = 50 + 43 * Math.sin(angle);
        const y = 50 - 43 * Math.cos(angle);

        pixel.style.left = x + "%";
        pixel.style.top = y + "%";

        $("magicCircle").appendChild(pixel);
    }
}

function updateMagicCircle(position, target) {

    for (let i = 0; i < PIXEL_COUNT; i++) {

        const pixel = $("pixel" + i);

        pixel.className = "pixel";

        if (i >= ACTIVE_PIXELS) {

            pixel.classList.add("inactive");

        } else if (i === position && i === target) {

            pixel.classList.add("hit");

        } else if (i === target) {

            pixel.classList.add("target");

        } else if (i === position) {

            pixel.classList.add("moving");
        }
    }
}

// =============================================
// 5. Arduino 연결
// =============================================

async function connectArduino() {

    if (connecting) return;

    if (!("serial" in navigator)) {

        showMessage(
            "Chrome 또는 Edge 브라우저에서 실행해 주세요.",
            "error"
        );

        return;
    }

    connecting = true;
    updateConnection();

    try {

        port = await navigator.serial.requestPort();

        await port.open({
            baudRate: 115200,
            dataBits: 8,
            stopBits: 1,
            parity: "none",
            flowControl: "none"
        });

        writer = port.writable.getWriter();
        reader = port.readable.getReader();

        connected = true;
        sensorReady = false;
        receiveBuffer = "";

        showMessage(
            "Arduino 연결 완료. 센서를 준비하는 중입니다.",
            "success"
        );

        readSerial();

    } catch (error) {

        console.error(error);

        await disconnectArduino();

        showMessage(
            "연결 실패: 시리얼 모니터가 열려 있는지 확인하세요.",
            "error"
        );

    } finally {

        connecting = false;
        updateConnection();
    }
}

// =============================================
// 6. 연결 해제
// =============================================

async function disconnectArduino() {

    connected = false;
    sensorReady = false;

    updateConnection();

    if (reader) {
        try {
            await reader.cancel();
        } catch (error) {
            console.error(error);
        }
    }

    if (writer) {

        try {
            await writer.close();
        } catch (error) {
            console.error(error);
        }

        writer.releaseLock();
        writer = null;
    }

    if (port) {

        try {
            await port.close();
        } catch (error) {
            console.error(error);
        }

        port = null;
    }

    showMessage("Arduino 연결이 해제되었습니다.");
}

// =============================================
// 7. UART 패킷 전송
// =============================================

async function sendCommand(cmd) {

    if (!connected || !writer) {
        return;
    }

    const hex = cmd.toString(16)
        .toUpperCase()
        .padStart(2, "0");

    // STX + CMD + LEN + ETX

    const packet = "<" + hex + "00>";

    try {

        await writer.write(
            new TextEncoder().encode(packet)
        );

        console.log("TX:", packet);

    } catch (error) {

        showMessage(
            "명령 전송에 실패했습니다.",
            "error"
        );
    }
}

// =============================================
// 8. UART 데이터 수신
// =============================================

async function readSerial() {

    const activeReader = reader;
    const decoder = new TextDecoder();

    try {

        while (connected) {

            const { value, done } =
                await activeReader.read();

            if (done) break;

            if (value) {

                receiveBuffer += decoder.decode(
                    value,
                    { stream: true }
                );

                processBuffer();
            }
        }

    } catch (error) {

        console.error(error);

    } finally {

        activeReader.releaseLock();

        if (reader === activeReader) {
            reader = null;
        }

        if (connected) {

            await disconnectArduino();

            showMessage(
                "Arduino 연결이 끊어졌습니다.",
                "error"
            );
        }
    }
}

// =============================================
// 9. 패킷 분리
// =============================================

function processBuffer() {

    while (true) {

        const start = receiveBuffer.indexOf("<");

        if (start === -1) {

            receiveBuffer = "";
            return;
        }

        receiveBuffer = receiveBuffer.slice(start);

        const end = receiveBuffer.indexOf(">");

        if (end === -1) {

            if (receiveBuffer.length > 256) {
                receiveBuffer = "";
            }

            return;
        }

        const nested = receiveBuffer.lastIndexOf(
            "<", end
        );

        const packet = receiveBuffer.slice(
            nested + 1, end
        );

        receiveBuffer =
            receiveBuffer.slice(end + 1);

        parsePacket(packet);
    }
}

// =============================================
// 10. 패킷 분석
// =============================================

function parsePacket(packet) {

    if (packet.length < 4) return;

    if (!/^[0-9A-Fa-f]{4}/.test(packet)) {
        return;
    }

    const cmd = parseInt(
        packet.slice(0, 2), 16
    );

    const length = parseInt(
        packet.slice(2, 4), 16
    );

    const data = packet.slice(4);

    if (data.length !== length) {

        console.warn("잘못된 패킷:", packet);
        return;
    }

    switch (cmd) {

        case 0x80:

            console.log("ACK:", data);
            break;

        case 0x90:

            handleEvent(data);
            break;

        case 0x91:

            handleStatus(data);
            break;

        case 0xFF:

            handleError(data);
            break;
    }
}

// =============================================
// 11. 센서 및 게임 상태 처리
// =============================================

function handleStatus(data) {

    const values = data.split(",").map(Number);

    if (
        values.length !== 10 ||
        !values.every(Number.isFinite)
    ) {
        return;
    }

    const [
        stage,
        temperature,
        humidity,
        inputCode,
        light,
        distance,
        hold,
        position,
        target,
        pot
    ] = values;

    if (
        !Number.isInteger(stage) ||
        stage < 0 ||
        stage > 4
    ) {
        return;
    }

    sensorReady =
        temperature !== -999 &&
        humidity !== -999;

    const previousStage = currentStage;

    showStage(stage);

    $("temperature").textContent =
        temperature === -999 ? "--" : temperature;

    $("humidity").textContent =
        humidity === -999 ? "--" : humidity;

    $("inputCode").textContent =
        String(inputCode).padStart(2, "0");

    $("lightValue").textContent = light;

    $("distanceValue").textContent =
        distance < 0 ? "--" : distance + "cm";

    const darkOK = light <= DARK_THRESHOLD;

    const distanceOK =
        distance >= DISTANCE_MIN &&
        distance <= DISTANCE_MAX;

    $("lightCard").classList.toggle(
        "good", darkOK
    );

    $("distanceCard").classList.toggle(
        "good", distanceOK
    );

    $("lightCondition").textContent =
        darkOK ? "감시 차단 완료" : "450 이하로 낮추세요";

    const progress = Math.max(
        0,
        Math.min(100, hold / HOLD_TIME * 100)
    );

    $("holdBar").style.width = progress + "%";

    $("holdTime").textContent =
        (Math.min(hold, HOLD_TIME) / 1000)
            .toFixed(1) + " / 2.0초";

    updateMagicCircle(position, target);

    if (stage === 0 && sensorReady) {

        showMessage(
            "준비 완료. 게임 시작 버튼 또는 SW1을 누르세요."
        );

    } else if (stage === 4 && previousStage !== 4) {

        showMessage(
            "모든 봉인이 해제되었습니다!",
            "success"
        );
    }
}

// =============================================
// 12. 게임 이벤트 처리
// =============================================

function handleEvent(event) {

    switch (event) {

        case "SYSTEM_READY":

            sensorReady = false;

            showStage(0);

            showMessage(
                "시스템 준비 중입니다. 잠시 후 시작할 수 있습니다."
            );

            break;

        case "RESET":

            showStage(0);

            showMessage(
                "게임이 초기화되었습니다."
            );

            break;

        case "STAGE1_START":

            showStage(1);

            showMessage(
                "첫 번째 봉인의 비밀 암호를 입력하세요."
            );

            break;

        case "WRONG_CODE":

            showMessage(
                "잘못된 암호입니다. 다시 시도하세요.",
                "error"
            );

            break;

        case "STAGE1_CLEAR":

            showMessage(
                "첫 번째 봉인이 해제되었습니다!",
                "success"
            );

            break;

        case "STAGE2_START":

            showStage(2);

            showMessage(
                "마녀의 눈을 가리고 거리를 유지하세요."
            );

            break;

        case "HOLD_SENSORS":

            showMessage(
                "밝기와 거리 조건을 동시에 2초간 유지하세요."
            );

            break;

        case "STAGE2_CLEAR":

            showMessage(
                "두 번째 봉인이 해제되었습니다!",
                "success"
            );

            break;

        case "STAGE3_START":

            showStage(3);

            showMessage(
                "실제 마법진의 목표 LED가 흰색일 때 SW1을 누르세요."
            );

            break;

        case "WRONG_TIMING":

            showMessage(
                "마법의 빛을 놓쳤습니다. 다시 시도하세요!",
                "error"
            );

            break;

        case "STAGE3_CLEAR":

            showMessage(
                "마지막 봉인이 해제되었습니다!",
                "success"
            );

            break;

        case "ESCAPE_SUCCESS":

            showStage(4);

            showMessage(
                "탈출 성공! 상자의 잠금이 해제되었습니다.",
                "success"
            );

            break;

        case "PONG":

            console.log("Arduino communication OK");

            break;
    }
}

// =============================================
// 13. 오류 처리
// =============================================

function handleError(error) {

    const messages = {

        SENSOR_NOT_READY:
            "센서 준비 중입니다. 잠시 후 다시 시작하세요.",

        GAME_BUSY:
            "이미 게임이 진행 중입니다.",

        BAD_FRAME:
            "잘못된 통신 패킷입니다.",

        BAD_HEX:
            "패킷 형식 오류가 발생했습니다.",

        BAD_LENGTH:
            "데이터 길이가 올바르지 않습니다.",

        UNKNOWN_CMD:
            "지원하지 않는 명령입니다.",

        UNEXPECTED_DATA:
            "잘못된 명령 데이터입니다.",

        TIMEOUT:
            "통신 시간이 초과되었습니다.",

        OVERFLOW:
            "수신 버퍼 오류가 발생했습니다."
    };

    showMessage(
        messages[error] || "통신 오류: " + error,
        "error"
    );
}

// =============================================
// 14. 버튼 이벤트
// =============================================

$("connectBtn").addEventListener(
    "click",
    async () => {

        if (connected) {

            // 게임 초기화 후 연결 해제
            await sendCommand(0x02);

            await disconnectArduino();

        } else {

            await connectArduino();
        }
    }
);

$("startBtn").addEventListener(
    "click",
    () => sendCommand(0x01)
);

$("resetBtn").addEventListener(
    "click",
    () => sendCommand(0x02)
);

$("restartBtn").addEventListener(
    "click",
    () => sendCommand(0x02)
);

// =============================================
// 15. 초기 실행
// =============================================

createMagicCircle();
updateConnection();

if ("serial" in navigator) {

    navigator.serial.addEventListener(
        "disconnect",
        event => {

            if (event.target === port && connected) {

                disconnectArduino();
            }
        }
    );
}
