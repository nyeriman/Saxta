# Interactive Windows Desktop

Windows 10 və 11 üçün interaktiv masaüstü effektləri tətbiqi. Hədəf davranışda yağan qar yalnız masaüstünün görünən hissələrində görünür. Kiçildilmiş pəncərənin qar ehtiyatı arxa planda artır və pəncərə bərpa olunanda onun üst kənarında görünür.

**Cari vəziyyət.** `v0.1.0-rc.1` yerli baxış namizədidir. Qarın açıq tətbiqlərin üzərində görünməsi bu namizəddə məlum problemdir. Növbəti implementasiya Antigravity-də [desktop davranışının qəbul meyarlarından](ROADMAP.md#növbəti-düzəliş--qarın-görünmə-qaydası) başlayır.

- [Yol xəritəsi](ROADMAP.md)
- [Texniki araşdırma və sınaq nəticələri](research/stage-1.md)
- [Layihədə işləmək üçün qısa qaydalar](AGENTS.md)

## Git və versiyalar

`main` əsas iş tarixçəsidir. Hər işlək addımı qısa və aydın commit ilə qeyd et. Bir neçə commit tələb edən dəyişiklik üçün qısaömürlü branch aç və yoxlamadan sonra `main`-ə birləşdir.

`stage-1` araşdırma mərhələsinin sonunu göstərir. İlk quraşdırıla bilən alpha üçün `v0.1.0`, alpha düzəlişləri üçün `v0.1.1` kimi tag-lər istifadə edilir. Buraxılış qeydlərində istifadəçi üçün görünən dəyişiklikləri və məlum məhdudiyyətləri qeyd et.

`research/upstream/` içindəki klonlar yerli araşdırma üçündür. URL-lər və dəqiq commit-lər texniki araşdırmada qeyd olunub. Tətbiqə götürülən upstream kodla birlikdə müvafiq MIT lisenziyası və müəlliflik bildirişi saxlanmalıdır.

## Mənbədən yığmaq

LayerSnow `f31ec8e` bazası `src/` və `res/` qovluqlarındadır. [MIT lisenziyası](LICENSE-LayerSnow) repozitoriyada saxlanılır.

Portativ LLVM-MinGW yolunu `build.ps1` skriptinə `-Toolchain` ilə ver və layihə kökündən `./build.ps1` çalışdır. Standart alət yolu [build sınağında](research/stage-2-build.md) göstərilib. Çıxış faylı `build/qar/Qar-Setup.exe`-dir.

Yığılmış qarı hər monitorun taskbar xətti boyunca kürümək üçün tray menyusunda **Run snowplow** seç və ya `Ctrl+Alt+P` bas.

Pəncərələrin üst kənarlarına dekorativ işıqlar əlavə etmək üçün Qar ayarlarında **Decorative window lights** seçimini aktiv et.

Qar topu düzəltmək üçün tray menyusunda **Toggle snowball mode** seç və ya `Ctrl+Alt+B` bas. Drift üzərində sol düyməni basıb qarı yığ, topu sürüklə və burax. Kiçik topları böyük topların üstündən buraxaraq üç mərtəbəli qar adamı düzəlt. Sağ klik və ya `Ctrl+Alt+B` rejimi bağlayır.

**Energy saver (15 FPS)** render tezliyini 15 FPS ilə məhdudlaşdırır. Sessiyanın ekranı sönəndə Qar renderi dayandırır və ekran açılanda avtomatik davam edir.

## Alpha paketi

`Qar-Setup.exe` istifadəçi hesabına quraşdırma pəncərəsini açır. Quraşdırmadan yoxlamaq üçün `Qar-Setup.exe /portable` çalışdır. Quraşdırılmış nüsxəni Windows-un **Installed apps** bölməsindən silmək olar. Parametrlərin silinməsi uninstall pəncərəsində ayrıca seçimdir.

`./build.ps1 -Package` setup faylını, bu təlimatı və MIT bildirişini ZIP arxivinə yığır və arxivin SHA-256 dəyərini göstərir.

Build və sınaqların əhatəsi [yoxlama qeydlərində](research/stage-2-build.md) göstərilib.
