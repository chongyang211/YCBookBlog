use serde::{Deserialize, Serialize};
use serde_json::Value;
use tauri::AppHandle;
use tauri_plugin_dialog::DialogExt;

/// 宿主桥统一请求：`{ action: "域.动作", payload: {...} }`
#[derive(Debug, Deserialize)]
pub struct BoxHostCallRequest {
  pub action: String,
  #[serde(default)]
  pub payload: Value,
}

/// 宿主桥统一响应：成功时 `data` 有值，失败时 `error` 有值
#[derive(Debug, Serialize)]
pub struct BoxHostCallResponse {
  pub ok: bool,
  #[serde(skip_serializing_if = "Option::is_none")]
  pub data: Option<Value>,
  #[serde(skip_serializing_if = "Option::is_none")]
  pub error: Option<String>,
}

impl BoxHostCallResponse {
  fn success(data: Value) -> Self {
    Self { ok: true, data: Some(data), error: None }
  }
  fn failure(error: impl Into<String>) -> Self {
    Self { ok: false, data: None, error: Some(error.into()) }
  }
}

/// 解析 `file.save` 的 payload：suggestedName / mime（可空）/ data（base64）。
/// 纯函数，便于单测。
fn parse_file_save_payload(payload: &Value) -> Result<(String, String, Vec<u8>), String> {
  let name = payload
    .get("suggestedName")
    .and_then(|v| v.as_str())
    .map(str::trim)
    .filter(|s| !s.is_empty())
    .ok_or_else(|| "suggestedName is required".to_string())?
    .to_string();

  let mime = payload
    .get("mime")
    .and_then(|v| v.as_str())
    .unwrap_or("application/octet-stream")
    .to_string();

  let data_b64 = payload
    .get("data")
    .and_then(|v| v.as_str())
    .ok_or_else(|| "data (base64) is required".to_string())?;

  use base64::Engine as _;
  let bytes = base64::engine::general_purpose::STANDARD
    .decode(data_b64)
    .map_err(|e| format!("invalid base64 data: {e}"))?;

  Ok((name, mime, bytes))
}

/// `file.save`：弹出系统保存对话框，用户确认后写盘。
/// 用户取消不算错误：`ok=false` + `error="cancelled"`（前端按取消静默处理）。
fn file_save(app: &AppHandle, payload: &Value) -> BoxHostCallResponse {
  let (name, mime, bytes) = match parse_file_save_payload(payload) {
    Ok(v) => v,
    Err(e) => return BoxHostCallResponse::failure(e),
  };

  let mut dialog = app.dialog().file().set_file_name(&name);
  // 从建议文件名推导扩展名过滤器（无扩展名则不设过滤器）
  if let Some(dot) = name.rfind('.') {
    if dot + 1 < name.len() {
      let ext = &name[dot + 1..];
      dialog = dialog.add_filter(&format!("*.{ext}"), &[ext]);
    }
  }

  let Some(file_path) = dialog.blocking_save_file() else {
    return BoxHostCallResponse {
      ok: false,
      data: Some(serde_json::json!({ "cancelled": true })),
      error: Some("cancelled".to_string()),
    };
  };

  let path = match file_path.into_path() {
    Ok(p) => p,
    Err(e) => return BoxHostCallResponse::failure(format!("invalid save path: {e}")),
  };

  match std::fs::write(&path, &bytes) {
    Ok(()) => BoxHostCallResponse::success(serde_json::json!({
      "path": path.to_string_lossy(),
      "size": bytes.len(),
      "mime": mime,
    })),
    Err(e) => BoxHostCallResponse::failure(format!("write failed: {e}")),
  }
}

/// 宿主桥唯一入口：Web 侧 `boxHostCall(action, payload)` 对应此命令。
#[tauri::command]
async fn box_host_call(app: AppHandle, request: BoxHostCallRequest) -> BoxHostCallResponse {
  match request.action.as_str() {
    "file.save" => file_save(&app, &request.payload),
    other => BoxHostCallResponse::failure(format!("unknown action: {other}")),
  }
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
  tauri::Builder::default()
    .plugin(tauri_plugin_dialog::init())
    .setup(|app| {
      if cfg!(debug_assertions) {
        app.handle().plugin(
          tauri_plugin_log::Builder::default()
            .level(log::LevelFilter::Info)
            .build(),
        )?;
      }
      Ok(())
    })
    .invoke_handler(tauri::generate_handler![box_host_call])
    .run(tauri::generate_context!())
    .expect("error while building tauri application");
}

#[cfg(test)]
mod tests {
  use super::*;
  use serde_json::json;

  #[test]
  fn parse_file_save_minimal_payload_uses_default_mime() {
    let payload = json!({
      "suggestedName": "a.txt",
      "data": "aGVsbG8=" // "hello"
    });
    let (name, mime, bytes) = parse_file_save_payload(&payload).unwrap();
    assert_eq!(name, "a.txt");
    assert_eq!(mime, "application/octet-stream");
    assert_eq!(bytes, b"hello");
  }

  #[test]
  fn parse_file_save_full_payload_keeps_mime() {
    let payload = json!({
      "suggestedName": "clip.png",
      "mime": "image/png",
      "data": ""
    });
    let (name, mime, bytes) = parse_file_save_payload(&payload).unwrap();
    assert_eq!(name, "clip.png");
    assert_eq!(mime, "image/png");
    assert!(bytes.is_empty());
  }

  #[test]
  fn parse_file_save_rejects_blank_name_and_bad_base64() {
    let blank = parse_file_save_payload(&json!({ "suggestedName": "  ", "data": "" }));
    assert!(blank.is_err());

    let no_name = parse_file_save_payload(&json!({ "data": "" }));
    assert!(no_name.is_err());

    let bad_b64 = parse_file_save_payload(&json!({ "suggestedName": "a", "data": "!!!" }));
    assert!(bad_b64.is_err());
  }

  #[test]
  fn unknown_action_responds_not_ok() {
    // 不经 tauri 直接验证分发语义：unknown action 的响应形态
    let resp = BoxHostCallResponse::failure(format!("unknown action: {}", "nope.nope"));
    assert!(!resp.ok);
    assert_eq!(resp.error.as_deref(), Some("unknown action: nope.nope"));
    assert!(resp.data.is_none());
  }

  #[test]
  fn cancel_shape_carries_cancelled_data() {
    let resp = BoxHostCallResponse {
      ok: false,
      data: Some(json!({ "cancelled": true })),
      error: Some("cancelled".to_string()),
    };
    assert!(!resp.ok);
    assert_eq!(resp.data.unwrap()["cancelled"], json!(true));
  }
}
