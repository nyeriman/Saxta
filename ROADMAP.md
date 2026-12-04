# Yol xəritəsi

| Mərhələ | İş | Tamamlanma meyarı |
| --- | --- | --- |
| **1 · Araşdırma** ✓ | Üç layihəni müqayisə et və texniki baza seç. | LayerSnow seçimi, mənbə commit-ləri və tətbiqi yoxlamalar [hesabatda](research/stage-1.md) qeyd olunub. |
| **2 · Nüvə** | LayerSnow-u mənbədən yığ. Bir monitorda şəffaf GPU overlay-i yoxla. Pəncərə və taskbar izləməsini, qar hissəciklərini və toqquşmanı qoş. Çoxmonitorlu rejimi və DPI dəyişikliklərini dəstəklə. | Overlay fokus və klikləri tutmur, qar pəncərə və taskbar sərhədlərinə reaksiya verir, fərqli DPI-li monitorlarda düzgün görünür. |
| **3 · Qış rejimi** | Qarın yığılması və kursorla dağılması, qar topu və qar adamı, qarkürüyən maşın, dekorativ işıqlar. | Hər funksiya ayrıca yoxlanır və aktiv qarşılıqlı əlaqə bitəndə adi masaüstü idarəetməsi bərpa olunur. |
| **4 · UI və optimizasiya** | Tray, effekt ayarları, tam ekranda fasilə və enerji qənaəti. | 1080p, 4K və iki monitor ssenarilərində kadr vaxtı və resurs istifadəsi ölçülür. |
| **5 · Alpha** | Quraşdırma paketi, qısa istifadə təlimatı və `v0.1.0` tag-i. | Windows 10 və 11-də quraşdırma, işəsalma və silmə yoxlanır. |

## Növbəti düzəliş — qarın görünmə qaydası

`v0.1.0-rc.1`-də qar açıq tətbiqlərin üzərində də görünür. Aşağıdakı düzəliş və sınaqlar Antigravity-də növbəti implementasiya işidir.

| Ssenari | Qəbul meyarı |
| --- | --- |
| Açıq tətbiq | Yağan qar yalnız masaüstünün boş, görünən hissəsində çəkilir. Qar dənələri tətbiqin məzmununu örtmür. |
| Kiçildilmiş pəncərə | Həmin pəncərənin qar yığını arxa planda artır. Pəncərənin əvvəlki yerində ekranda qar yığını görünmür. |
| Bərpa olunmuş pəncərə | Arxa planda yığılmış qar həmin pəncərənin cari üst kənarında görünür. Yağan qar tətbiqin məzmun sahəsindən kənarda qalır. |
| Üst-üstə düşən pəncərələr | Ön pəncərə arxadakı pəncərənin qar yığınının örtdüyü hissəsini gizlədir. |

Əvvəl bir normal pəncərə ilə açıq → kiçildilmiş → bərpa olunmuş ardıcıllığını yoxla. Sonra iki üst-üstə düşən pəncərə və bütün ekranı örtən tətbiqlə təkrarla. Açıq tətbiqin məzmunu üzərində görünən ilk qar dənəsi sınağın uğursuz olması deməkdir.

## Alpha yoxlamaları

1. ✓ Mənbədən build, GPU kadrı, şəffaf kompozisiya və monitor başına render səthləri [yoxlanıb](research/stage-2-build.md).
2. ✓ Canlı klik altdakı sınaq pəncərəsinə çatdı. Canlı çərçivəsiz tam ekran sınağında qar dayandı və sonra bərpa olundu. Qar topunun tutulması, sürüklənməsi və buraxılması Win32 mesaj sınağından keçdi. Fiziki siçanla sürükləmə və oyuna məxsus tam ekran rejimi açıqdır.
3. İkinci fiziki monitorla fərqli DPI və ekranın qoşulub-ayrılması sınağını apar.
4. Təmiz Windows 10 və 11 profillərində quraşdırma, təkrar quraşdırma, işəsalma və silməni yoxla. Sonra alpha tag-ini yarat.
