# Yol xəritəsi

| Mərhələ | İş | Tamamlanma meyarı |
| --- | --- | --- |
| **1 · Araşdırma** ✓ | Üç layihəni müqayisə et və texniki baza seç. | LayerSnow seçimi, mənbə commit-ləri və tətbiqi yoxlamalar [hesabatda](research/stage-1.md) qeyd olunub. |
| **2 · Nüvə** ✓ | LayerSnow-u mənbədən yığ. Bir monitorda şəffaf GPU overlay-i yoxla. Pəncərə və taskbar izləməsini, qar hissəciklərini və toqquşmanı qoş. Çoxmonitorlu rejimi və DPI dəyişikliklərini dəstəklə. | Overlay fokus və klikləri tutmur, qar pəncərə və taskbar sərhədlərinə reaksiya verir, fərqli DPI-li monitorlarda düzgün görünür. |
| **3 · Qış rejimi** ✓ | Qarın yığılması və kursorla dağılması, limitsiz qar topu və qar adamı, Şaxta baba, stickman-lər, qarkürüyən maşın, dekorativ işıqlar. | Hər funksiya ayrıca yoxlanır və aktiv qarşılıqlı əlaqə bitəndə adi masaüstü idarəetməsi bərpa olunur. |
| **4 · UI və optimizasiya** ✓ | Şəffaf ağ-buz tray menyusu (Azərbaycan dili standart), `ID2D1SpriteBatch` & geometri keşi, tam ekranda fasilə və 15 FPS enerji qənaəti. | 1080p, 4K və iki monitor ssenarilərində kadr vaxtı və resurs istifadəsi ölçülür. |
| **5 · Buraxılış (v0.1.0)** ✓ | İki kliklə (`Saxta.exe`) işə düşən icra faylı, quraşdırma paketi (`Saxta-Setup.exe`), ZIP arxivi və GitHub README. | Windows 10 və 11-də yığma, paketləmə və avtomatlaşdırılmış C++ yoxlamaları keçir. |

## Final buraxılış — Şaxta (`v0.1.0`) ✓

Layihə **Şaxta** adı ilə yekunlaşdırıldı: standart interfeys dili Azərbaycan dili (`AZ`) edildi, `Saxta.exe` quraşdırmasız birbaşa iki kliklə işə salınır, kompakt tray menyusu şəffaf süd-ağ şaxtalı şüşə üslubunda yenidən dizayn olundu və GitHub buraxılışı üçün sənədləşdirmə tamamlandı.

## Növbəti düzəliş — qarın görünmə qaydası ✓

`v0.1.0-rc.1`-də qar açıq tətbiqlərin üzərində də görünürdü. Standart rejim `MODE_BEHIND` edildi, `Renderer::DrawFlakes` Direct2D görünən masaüstü maskası ilə pəncərələrin məzmununu tam kəsdi, kiçildilmiş pəncərələrin qar yığını isə arxa planda saxlanılıb artırılaraq bərpa zamanı cari üst kənarında göstərildi.

| Ssenari | Qəbul meyarı |
| --- | --- |
| Açıq tətbiq ✓ | Yağan qar yalnız masaüstünün boş, görünən hissəsində çəkilir. Qar dənələri tətbiqin məzmununu örtmür. |
| Kiçildilmiş pəncərə ✓ | Həmin pəncərənin qar yığını arxa planda artır. Pəncərənin əvvəlki yerində ekranda qar yığını görünmür. |
| Bərpa olunmuş pəncərə ✓ | Arxa planda yığılmış qar həmin pəncərənin cari üst kənarında görünür. Yağan qar tətbiqin məzmun sahəsindən kənarda qalır. |
| Üst-üstə düşən pəncərələr ✓ | Ön pəncərə arxadakı pəncərənin qar yığınının örtdüyü hissəsini gizlədir. |

D3D11/Direct2D GPU kadr readback (`render-check`) və fizika/saxlama (`visibility-check`) sınaqlarında açıq → kiçildilmiş → bərpa olunmuş, üst-üstə düşən iki pəncərə və bütün ekranı örtən pəncərə ssenarilərində tətbiq məzmunu üzərində 0 qar pikseli təsdiqləndi. Canlı DWM ekran görüntüsü sınağı (`BitBlt`) cari qeyri-interaktiv sessiyada `ERROR_ACCESS_DENIED (5)` ilə bloklandı.

## Alpha yoxlamaları

1. ✓ Mənbədən build, GPU kadrı, şəffaf kompozisiya və monitor başına render səthləri [yoxlanıb](research/stage-2-build.md).
2. ✓ Canlı klik altdakı sınaq pəncərəsinə çatdı. Canlı çərçivəsiz tam ekran sınağında qar dayandı və sonra bərpa olundu. Qar topunun tutulması, sürüklənməsi və buraxılması Win32 mesaj sınağından keçdi. Fiziki siçanla sürükləmə və oyuna məxsus tam ekran rejimi açıqdır.
3. İkinci fiziki monitorla fərqli DPI və ekranın qoşulub-ayrılması sınağını apar.
4. Təmiz Windows 10 və 11 profillərində quraşdırma, təkrar quraşdırma, işəsalma və silməni yoxla. Sonra alpha tag-ini yarat.
