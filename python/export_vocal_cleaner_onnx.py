"""
YO WELL — Research & ONNX Export Utility
Exports lightweight spectral vocal-cleaner masks for:
  - Windows x64 Pro (32-band FP32 ONNX model)
  - Windows x86 Lite (16-band INT8 quantized ONNX model)
"""

import argparse
from pathlib import Path
import torch
import torch.nn as nn


class VocalMaskNet(nn.Module):
    def __init__(self, num_bands: int, hidden_dim: int):
        super().__init__()
        self.net = nn.Sequential(
            nn.Linear(num_bands, hidden_dim),
            nn.SiLU(),
            nn.Linear(hidden_dim, hidden_dim),
            nn.SiLU(),
            nn.Linear(hidden_dim, num_bands),
            nn.Sigmoid(),
        )

    def forward(self, band_log_power: torch.Tensor) -> torch.Tensor:
        return 0.08 + 0.92 * self.net(band_log_power)


def export_model(num_bands: int, hidden_dim: int, out_path: Path, quantize_int8: bool) -> None:
    model = VocalMaskNet(num_bands, hidden_dim).eval()
    dummy = torch.randn(1, num_bands, dtype=torch.float32)

    raw_path = out_path.with_suffix(".fp32.onnx") if quantize_int8 else out_path
    torch.onnx.export(
        model,
        dummy,
        str(raw_path),
        input_names=["band_log_power"],
        output_names=["band_gain_mask"],
        opset_version=17,
        dynamic_axes=None,
    )

    if quantize_int8:
        from onnxruntime.quantization import QuantType, quantize_dynamic
        quantize_dynamic(str(raw_path), str(out_path), weight_type=QuantType.QInt8)
        raw_path.unlink(missing_ok=True)

    print(f"[YO WELL] Exported ONNX model -> {out_path}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--out-dir", type=Path, default=Path("assets/models"))
    args = parser.parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)

    export_model(32, 64, args.out_dir / "yowell_cleaner_x64_fp32.onnx", quantize_int8=False)
    export_model(16, 32, args.out_dir / "yowell_cleaner_x86_int8.onnx", quantize_int8=True)
