# FPGA-hdmi-passthrough-PYNQ-Z1
本プロジェクトはFPGAボード「PYNQ-Z1」を用いたHDMIパススルーシステムの実装例である。
PCから入力されたHDMI映像をFPGA上で処理し、外部ディスプレイへリアルタイムに出力する。
PCからの入力映像、外部ディスプレイへの出力映像ともに1920×1080の解像度を想定している。

## 開発環境
- FPGAボード：PYNQ-Z1
- FPGAデバイス：Xilinx Zynq-7000 XC7Z020
- OS：Windows 11
- 開発ツール：
  - AMD Vivado 2025.1
  - AMD Vitis 2025.1

**注意**  
本プロジェクトは Vivado / Vitis **2025.1** を前提としている。  
他のバージョンでは正しく動作しない可能性がある。

## 実行方法
1. 空のフォルダ（例：project1）を予め準備し、そのフォルダ直下に本プロジェクトをダウンロードする
2. Vivadoプロジェクトを確認するには（`project1.xpr`）を開く
3. vitis embedded developmentを開き、Workspaceにproject1vitisを指定する
3. project1_plarformとproject1_componentともにBuildする
4. PCからPYNQ-Z1のHDMI入力へ、PYNQ-Z1のHDMI出力を外部ディスプレイへ接続し、PYNQ-Z1の電源をONにする
5. Vitis上で実行して、HDMIパススルー映像が表示されることを確認する

