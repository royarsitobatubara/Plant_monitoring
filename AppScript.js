function doGet(e) {
  // Buka sheet aktif pertama
  var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
  
  // Cek apakah parameter dari ESP32 diterima
  if (!e || !e.parameter) {
    return ContentService.createTextOutput("Error: Tidak ada parameter yang dikirim.");
  }

  // Ambil data dari parameter URL ESP32
  var timestemp = e.parameter.timestemp || "";
  var hum       = e.parameter.hum || "";
  var temp      = e.parameter.temp || "";
  var soil      = e.parameter.soil || "";
  var pump      = e.parameter.pump || "";

  // Hitung nomor urut otomatis (baris terakhir dikurangi 1 baris header)
  var lastRow = sheet.getLastRow();
  var no = lastRow; 

  // Susun data sesuai urutan kolom A sampai F
  var rowData = [
    no,
    timestemp,
    hum,
    temp,
    soil,
    pump
  ];

  // Tambahkan baris baru ke spreadsheet
  sheet.appendRow(rowData);

  // Kirim balasan sukses ke ESP32
  return ContentService.createTextOutput("Berhasil menyimpan data ke baris " + (lastRow + 1));
}