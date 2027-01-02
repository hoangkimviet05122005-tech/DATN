import ipaddress
import math
import httpx


class Home:
    def __init__(self, config, transport=None):
        self.config = config
        self.client = httpx.Client(timeout=3, trust_env=False, transport=transport)

    def request(self, device, state=None):
        config = self.config
        if not config.home_ip or not config.api_key:
            return "Anh chưa cấu hình địa chỉ hoặc khóa của bo Home."
        ip = ipaddress.IPv4Address(config.home_ip)
        headers = {"X-API-Key": config.api_key}
        if device == "door":
            if not config.door_key:
                return "Chưa cấp quyền điều khiển cửa."
            headers["X-Door-Key"] = config.door_key
        url = f"http://{ip}/api/{device}"
        try:
            if state:
                response = self.client.post(url, headers=headers, json={"state": state})
            else:
                response = self.client.get(url, headers=headers)
            if response.status_code in (401, 403):
                return "Bo Home từ chối quyền truy cập."
            if response.status_code == 409:
                return "Thiết bị đang bận, anh thử lại sau nhé."
            if response.status_code != 200:
                return "Bo Home báo lỗi. Em chưa xác nhận được kết quả."
            data = response.json()
            if not isinstance(data, dict) or data.get("success") is not True:
                raise ValueError
            if state and (data.get("device"), data.get("state")) != (device, state):
                raise ValueError
            return data
        except (httpx.HTTPError, ValueError):
            return "Em chưa nhận được phản hồi hợp lệ từ Home. Anh kiểm tra lại giúp em nhé."

    def execute(self, device, state):
        if device == "status":
            return self.status(state)
        if device == "sensors":
            return self.sensors(state)
        if device == "both":
            # Home có hai API riêng. Kiểm tra từng phản hồi và báo đúng phần thất bại.
            led = self.control("led", state)
            fan = self.control("fan", state)
            return f"{led} {fan}"
        return self.control(device, state)

    def control(self, device, state):
        result = self.request(device, state)
        if isinstance(result, str):
            name = {"led": "Đèn", "fan": "Quạt", "door": "Cửa", "buzzer": "Còi"}[device]
            return f"{name}. {result}"
        if device == "door":
            action = "mở" if state == "OPEN" else "đóng"
            return f"Home đã nhận lệnh {action} cửa. Em chưa kiểm tra được vị trí cửa."
        if device == "buzzer":
            return "Home đã nhận lệnh thử còi."
        action = "bật" if state == "ON" else "tắt"
        name = "quạt" if device == "fan" else "đèn"
        return f"Home đã {action} {name}."

    def status(self, kind="all"):
        data = self.request("status")
        if isinstance(data, str):
            return data
        states = {"ON": "bật", "OFF": "tắt"}
        fan = states.get(data.get("fan"), "chưa rõ")
        led = states.get(data.get("led"), "chưa rõ")
        door = {"OPEN": "Lệnh cửa gần nhất là mở.", "CLOSE": "Lệnh cửa gần nhất là đóng."}
        last_door = door.get(data.get("door"), "Chưa rõ trạng thái cửa.")
        if kind == "led":
            return f"Đèn {led}."
        if kind == "fan":
            return f"Quạt {fan}."
        if kind == "door":
            return last_door + " Bo chưa có cảm biến vị trí cửa."
        return f"Quạt {fan}, đèn {led}. " + last_door

    def sensors(self, kind):
        data = self.request("sensors")
        if isinstance(data, str):
            return data
        age = data.get("sample_age_ms")
        if type(age) is not int or not 0 <= age <= 10000:
            return "Chưa có số đo mới từ Home."
        result = []
        for name, field, label, unit in [("temp", "temperature", "Nhiệt độ", "độ C"),
                                         ("humidity", "humidity", "Độ ẩm", "phần trăm")]:
            if kind not in (name, "all", "climate"):
                continue
            value = data.get(field)
            if data.get("dht_valid") is True and type(value) in (int, float) and math.isfinite(value):
                number = f"{value:g}".replace(".", ",")
                result.append(f"{label} là {number} {unit}.")
            else:
                result.append(f"{label} chưa đo được.")
        if kind in ("gas", "all"):
            if data.get("gas_alarm") is True:
                result.append("Còi cảnh báo khí đang được kích hoạt.")
            if data.get("gas_ready") is True and type(data.get("gas_mv")) is int:
                result.append(f"Điện áp cảm biến khí là {data['gas_mv']} mi li vôn.")
                if not data.get("gas_threshold_mv"):
                    result.append("Chưa đặt ngưỡng cảnh báo.")
            else:
                result.append("Cảm biến khí chưa sẵn sàng.")
        return " ".join(result)
