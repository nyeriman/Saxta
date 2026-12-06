# ❄️ Şaxta — Windows Masaüstü Qış Tətbiqi

**Şaxta**, Windows 10 və 11 masaüstünüzə real vaxtda GPU-sürətləndirilmiş qış atmosferi gətirən yüngül, interaktiv C++17 / Direct2D / DirectComposition tətbiqidir. Yağan qar açıq tətbiqlərin məzmununu örtmədən yalnız görünən masaüstü və pəncərə kənarlarında toplanır; kursorla limitsiz qar topları yarada, Şaxta baba və stickman-lərlə oynaya bilərsiniz.

## 🚀 Yükləmə və işə salma (1 klik)

Heç bir əlavə proqram və ya quraşdırma tələb olunmur:

1. **GitHub Releases** bölməsindən `Saxta-0.1.0-x64.zip` arxivini yükləyin və çıxarın.
2. **`Saxta.exe`** faylının üzərinə **iki dəfə klikləyin (double-click)** — tətbiq dərhal işə düşəcək və saatın yanında (sistem tray-də) qar dənəsi işarəsi görünəcək.
3. Tray işarəsinə klikləyərək şəffaf süd-ağ qış menyusunu açın.

> **İstəyə bağlı quraşdırma:** Başlat menyusu qısayolu və Windows ilə avtomatik başlatma üçün paketdəki `Saxta-Setup.exe` faylından (və ya `Saxta.exe /install` əmrindən) istifadə edə bilərsiniz. İstənilən vaxt Windows **Installed apps** bölməsindən silmək mümkündür.

## ✨ Əsas xüsusiyyətlər

- **Pəncərə arxası ağıllı qar fizikası:** Yağan qar yalnız masaüstünün boş görünən hissələrində görünür. Kiçildilmiş (minimized) pəncərələrin qarı arxa planda yığılmağa davam edir və bərpa olunduqda pəncərənin üst kənarında görünür.
- **Limitsiz və sərhəd xətsiz qar topları:** İstənilən qar yığınının üstünə gəldikdə kursor əl işarəsinə çevrilir. Klikləyib sağa-sola sürüşdürərək limitsiz böyüklükdə qar topları düzəldə, yavaşca buraxaraq qar adamı yığa, yüksəkdən ataraq yerə/pəncərəyə dəyəndə qar parçalarına dağıda bilərsiniz.
- **Stickman qartopu oyunu və paraşütlər:** Ekranın sağ, sol və orta hissələrində gəzən və yuxarıdan paraşütlə enən stickman-lər qartopu oynayır, mini qar adamları tikir, hədiyyələri götürürlər. Həm mini qar adamlarını, həm də stickman-ləri kursorla tutub başqa yerə (o cümlədən qar toplarının və açıq pəncərə barlarının üstünə) köçürmək olur — yüksəkdən buraxıldıqda və ya pəncərə kənarından tullananda paraşüt açırlar.
- **Uçan Şaxta baba (`Ctrl+Alt+S`):** Maral qoşqusu ilə uçaraq paraşütlü hədiyyələr atır; üstünə kliklədikdə qığılcım saçır və əlavə hədiyyələr buraxır.
- **Qartəmizləyən (`Ctrl+Alt+P`) və pəncərə işıqları:** Taskbar boyu qarı kürüyən qartəmizləyən maşın və pəncərə kənarlarında dekorativ bayram işıqları.
- **Şəffaf ağ-buz qış menyusu & yüksək optimizasiya:** Windows 11 Acrylic effekti, `ID2D1SpriteBatch`, geometri keşləmə, oyun/tam ekran rejimində avtomatik fasilə və **Enerji qənaəti (15 FPS)**.

## ⌨️ Qısa idarəetmə

| Əməliyyat | Nəticə |
| --- | --- |
| Tray qar dənəsinə klik | Şəffaf ağ qış menyusunu açır |
| Qar yığınını klikləyib sürüşdürmək | Limitsiz qar topu yaradır və böyüdür |
| Qar topu / mini qar adamı / stickman sürükləmə | Yerini dəyişir, yüksəkdən atanda parçalayır və ya paraşütlə endirir |
| Şaxta baba və ya hədiyyəyə klik | Əlavə hədiyyə buraxır / hədiyyəni partladır |
| `Ctrl + Alt + S` | Şaxta babanı dərhal çağırır |
| `Ctrl + Alt + P` | Qartəmizləyəni işə salır |

## 🛠️ Mənbədən yığmaq (Build)

Tələblər: Windows 10/11 (x64) və portativ LLVM-MinGW (`build/stage2/llvm-mingw-20261202-ucrt-x86_64`).

```powershell
# Yalnız Saxta.exe və Saxta-Setup.exe qurmaq üçün:
.\build.ps1

# GitHub buraxılış ZIP arxivini (Saxta-0.1.0-x64.zip) hazırlamaq üçün:
.\build.ps1 -Package
```

Hazır fayllar `build/qar/` qovluğunda (`Saxta.exe`, `Saxta-Setup.exe`, `Saxta-0.1.0-x64.zip`) yaradılır.

## 📦 GitHub repozitoriyasına yükləmə

Layihədə `.gitignore` faylı `build/` və yerli araşdırma qovluqlarını istisna edir. GitHub-da yeni repo yaradıb push etmək üçün:

```powershell
git init
git add .
git commit -m "Release Saxta v0.1.0"
git branch -M main
git remote add origin https://github.com/<istifadeci-adin>/<repo-adi>.git
git push -u origin main
```

Buraxılış yaratdıqdan sonra `Saxta-0.1.0-x64.zip` faylını GitHub Releases-ə əlavə edə və istəsəniz [src/common.h](src/common.h#L24) faylınızdakı `APP_REPO` sabitini öz repo ünvanınızla yeniləyə bilərsiniz.

## 📄 Lisenziya və istinadlar

Layihənin nüvəsi LayerSnow (`f31ec8e`) bazası üzərində qurulub; MIT lisenziyası və müəlliflik bildirişi [LICENSE-LayerSnow](LICENSE-LayerSnow) faylında qorunur. Yol xəritəsi və texniki ölçmələr: [ROADMAP.md](ROADMAP.md), [research/stage-1.md](research/stage-1.md), [research/stage-2-build.md](research/stage-2-build.md).
