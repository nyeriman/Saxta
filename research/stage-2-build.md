# Stage 2 — LayerSnow build və işəsalma

LayerSnow `f31ec8e` portativ LLVM-MinGW `20261202` (`ucrt-x86_64`) ilə Windows x64 üçün yığıldı. Alət arxivinin SHA-256 dəyəri GitHub metadatası ilə uyğun gəldi. Upstream mənbə kodunda dəyişiklik edilmədi. Hazır fayl Git-dən kənar `build/stage2/LayerSnow.exe` yolundadır. [LLVM-MinGW buraxılışı](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202)

Layihə kökündən təkrar build üçün portativ alət qovluğunu `build/stage2` altında aç və PowerShell-də aşağıdakı əmrləri icra et.

```powershell
$build = (Resolve-Path build/stage2).Path
$tools = Join-Path $build 'llvm-mingw-20261202-ucrt-x86_64/bin'
Set-Location research/upstream/desktop-snow-overlay
& "$tools/llvm-windres.exe" -I res res/app.rc "$build/app.res"
if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed' }
$sources = (Get-ChildItem src/*.cpp).FullName
& "$tools/clang++.exe" --target=x86_64-w64-windows-gnu `
    -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000002 `
    -include dxgi1_3.h -std=c++17 -O2 -DNDEBUG -municode -mwindows -static `
    $sources "$build/app.res" -o "$build/LayerSnow.exe" `
    -ld3d11 -ldxgi -ld2d1 -ldwrite -ldcomp -ldwmapi -lshcore `
    -luser32 -lgdi32 -lshell32 -lole32 -luuid -ladvapi32 -lcomctl32
if ($LASTEXITCODE -ne 0) { throw 'LayerSnow build failed' }
```

`/portable` rejimində yaradılan `LayerSnow.Overlay` pəncərəsi sınaq prosesinə aid idi, görünürdü və ön plandakı fokuslu pəncərə deyildi. `WS_EX_LAYERED`, `WS_EX_TRANSPARENT` və `WS_EX_NOACTIVATE` atributları təsdiqləndi. Görüntünün vizual keyfiyyəti, real kliklərin altdakı tətbiqə çatması və aktiv D3D11 adapterinin hardware və ya WARP olması bu sınaqda ayrıca ölçülmədi.

## D3D11 və klik hədəfi

- Müvəqqəti build-də WARP ehtiyat yolu söndürüldü və ilk uğurlu `Present` çağırışından sonra DXGI adapteri qeydə alındı. Nəticə `Present=S_OK`, `NVIDIA GeForce RTX 4070 SUPER`, vendor `10DE`, device `2783` oldu. Upstream iş ağacı təmiz qaldı.
- `WindowFromPoint` eyni ekran nöqtəsində LayerSnow açılmazdan əvvəl sınaq pəncərəsini qaytardı. Overlay açıldıqdan sonra həmin sınaq pəncərəsini qaytarmadı. Bu yoxlama real klik göndərmirdi. Klikin çatmasını ayrıca `WM_LBUTTONDOWN` müşahidəsi ilə yoxlamaq lazımdır.
- Vizual şəffaflıq və qarın görünüşü hələ yoxlanmayıb.

## Monitor başına render səthi

Qar ortaq D3D11 cihazı və simulyasiya ilə hər monitor üçün ayrıca overlay və swap chain yaradır. Render virtual masaüstü koordinatlarını monitorun lokal koordinatlarına çevirir. Ekran düzülüşü və ya DPI dəyişdikdə səthlər yenidən yaradılır. Overlay `WM_NCHITTEST` üçün `HTTRANSPARENT` qaytarır.

Mövcud 2560×1440 monitorla `/portable` sınağında görünən overlay-in sərhədləri monitorla tam üst-üstə düşdü və `HTTRANSPARENT` cavabı təsdiqləndi. Fiziki ikinci monitor, fərqli DPI, qoşub-ayırma və altdakı tətbiqə real klik çatması ayrıca sınaq tələb edir.

Rəngli sınaq pəncərəsinin üzərində işləyən Qar overlay-i masaüstü kadrından ölçüldü. 15 nümunədəki 280 500 pikseldən 279 863-ü fon rəngini saxladı, 357 parlaq piksel isə qarın göründüyünü təsdiqlədi. Sonrakı canlı sınaqda görünən qar qatının altındakı düyməyə klik çatdı və sınaq pəncərəsində sayğac 0-dan 1-ə keçdi.

## Enerji qənaəti

2560×1440 monitorda iki saniyəlik sınaqda render 30 FPS ayarında 59, enerji qənaətində isə 30 kadr təqdim etdi. Sınaq build-i sintetik Win32 ekran hadisəsi ilə ekran sönməsini yoxladı və bu vaxt yeni kadr təqdim edilmədi. Ekranın açılma hadisəsindən sonrakı iki saniyədə təqdimetmə yenidən başladı və 27 kadr ölçüldü. Ölçü kadr sayıdır. Batareya sərfi və fiziki ekranın söndürülməsi bu sınağa daxil edilməyib. [Windows sessiya ekranı hadisələri](https://learn.microsoft.com/en-us/windows/win32/power/power-setting-guids)

## Alpha quraşdırma paketi

Uninstaller quraşdırma qovluğunda yalnız `Qar.exe` və `uninstall.exe` fayllarını silir. Boş qovluğu götürür, digər faylları saxlayır. Windows x64 build-inin quraşdırma panelini yaratması yoxlanıldı. Alpha namizədinin ZIP arxivində setup, README və MIT bildirişi var. Quraşdırma və silmə dövrü təmiz Windows profili üzrə açıq yoxlamadır.

[`Test-AlphaPackage.ps1`](../tests/Test-AlphaPackage.ps1) standart rejimdə yalnız arxivin məzmununu və SHA-256 dəyərini yoxlayır. Təmiz Windows 10 və 11 sınaq profilində `-Archive <zip> -DisposableProfile` ilə quraşdırma, təkrar quraşdırma, quraşdırılmış tətbiqin işə düşməsi, silmə və əlavə faylların qorunması yoxlanır. Lokal mühitdə arxiv yoxlaması keçib. Tam dövr təcrid olunmuş Windows profili tələb edir.

## Render yükü

RTX 4070 SUPER və bir fiziki 2560×1440 monitor üzərində müxtəlif ölçülü D3D11 render səthləri ilə sınaq aparıldı. Qar intensivliyi 45%, hədəf 30 FPS idi. Bir saniyə isinmədən sonra beş saniyəlik pəncərədə təqdim olunan kadrlar və `Tick` çağırışının p95 müddəti ölçüldü. Yaddaş göstəricisi prosesin working set-i, CPU vaxtı isə proses başlayandan ölçülən göstəricidir.

| Render səthi | Kadr | p95 `Tick` | Yaddaş | CPU vaxtı |
| --- | ---: | ---: | ---: | ---: |
| 1920×1080 | 148 | 1,49 ms | 54,9 MiB | 390,6 ms |
| 3840×2160 | 149 | 1,74 ms | 56,0 MiB | 453,1 ms |
| 2 × 1920×1080, 100%/150% simulyasiyası | 296 | 2,81 ms | 57,3 MiB | 812,5 ms |

Bu ölçmələr render səthlərinin ölçüsünü və proses yükünü əhatə edir. Fiziki 4K və iki monitor, çoxlu açıq pəncərə, uzunmüddətli sabitlik, GPU vaxtaşırılığı və batareya sərfi ayrıca yoxlanmalıdır.

Git-də `v0.1.0-rc.1` kimi sabitlənmiş arxivdən çıxarılan EXE 2560×1440 monitorda 35 saniyə `/portable` rejimində fasiləsiz işləyib. Hər beş saniyədə proses və görünən overlay təsdiqləndi. Prosesin working set-i 57,4–58,3 MiB, açıq handle sayı 461–464, GDI obyektlərinin sayı 13 oldu. Bu qısa işəsalma sınağıdır. Uzunmüddətli sabitlik yoxlanmayıb.

## Sabit fizika addımı

Qar, qar topları və qarkürüyən maşın 60 Hz simulyasiya addımı ilə işləyir. Gecikmədən sonra bir render dövründə ən çox altı fizika addımı yerinə yetirilir. Deterministik iki saniyəlik sınaqda 15, 30 və 144 FPS girişləri eyni 120 addım, eyni hissəcik sayı, eyni nümunə hissəciyinin mövqeyi və eyni qarkürüyən maşın mövqeyi verdi. Üç saniyəlik gecikmədə altı addım həddi və sıfırlama yoxlanıldı.

Toqquşma sınaqları bir addımda keçilən səthlərdən ilk görünən səthin seçilməsini, dənə addımın sonunda artıq pəncərə kənarından çıxmış olsa belə təmasın tapılmasını, örtülmüş yığının keçilməsini və eyni hündürlükdə ön səthin seçilməsini təsdiqlədi.

Qar topu üçün sınaq build-i tray əmrini və overlay pəncərəsinin sol klik, sürükləmə, buraxma və sağ klik Win32 mesajlarını işlətdi. Pəncərə siçanı tutdu, topun kütləsi və mövqeyi dəyişdi, buraxıldıqda top düşməyə başladı, sağ klikdən sonra `HTTRANSPARENT` və `WS_EX_TRANSPARENT` bərpa olundu. Mesajlar avtomatik göndərildi. Fiziki siçanla sürükləmə ayrıca yoxlanmalıdır.

## Tam ekranda fasilə

Tam ekran pəncərə və ya oyun üçün Qar yalnız təsirlənən monitorların overlay-lərini gizlədir. Windows təqdimat rejimində bütün səthlər dayandırılır. İki süni monitor sahəsində sınaq build-i Win32 pəncərələrinin görünməsini üç addımda təsdiqlədi: hər ikisi görünür, birinci monitor gizlidir, sonra hər ikisi yenidən görünür. 2560×1440 fiziki monitorda sınaq pəncərəsi çərçivəsiz tam ekrana keçəndə qar dayandı və pəncərə normal ölçüyə qayıdanda bərpa olundu. Real oyunun aşkarlanması və fiziki ikinci monitor ayrıca yoxlanmalıdır.
