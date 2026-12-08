// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/ui/components/search_selection_bar.h"

#include "ayu/features/bulk_download/bulk_download.h"
#include "ayu/ui/boxes/download_videos_box.h"
#include "base/unique_qptr.h"
#include "lang/lang_keys.h"
#include "lang/lang_numbers_animation.h"
#include "ui/boxes/confirm_box.h"
#include "ui/effects/numbers_animation.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/fade_wrap.h"
#include "ui/painter.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "window/window_session_controller.h"

#include "styles/style_ayu_styles.h"
#include "styles/style_info.h"
#include "styles/style_layers.h"
#include "styles/style_media_player.h"

namespace AyuBulkDownload {
namespace {

[[nodiscard]] Ui::StringWithNumbers SelectedText(int count) {
	return tr::lng_media_selected_message(
		tr::now,
		lt_count,
		count,
		Ui::StringWithNumbers::FromString);
}

[[nodiscard]] QString BatchText(const DownloadBatch::State &state) {
	return tr::ayu_DownloadAddedOf(
		tr::now,
		lt_count_decimal,
		state.postsTotal,
		lt_added,
		Lang::FormatCountDecimal(state.posts));
}

[[nodiscard]] QString StopText(const DownloadBatch::State &state) {
	return tr::ayu_DownloadStopText(
		tr::now,
		lt_added,
		Lang::FormatCountDecimal(state.posts),
		lt_total,
		Lang::FormatCountDecimal(state.postsTotal));
}

} // namespace

void ShowSelectionBar(
		not_null<Ui::RpWidget*> parent,
		not_null<Window::SessionController*> controller,
		not_null<SearchSelection*> selection) {
	const auto owner = selection->lifetime().make_state<
		base::unique_qptr<Ui::FadeWrap<Ui::RpWidget>>>(
			base::make_unique_q<Ui::FadeWrap<Ui::RpWidget>>(
				parent.get(),
				object_ptr<Ui::RpWidget>(parent.get())));
	const auto outer = owner->get();
	outer->setDuration(st::infoTopBarDuration);
	const auto bar = outer->entity();
	const auto &st = st::infoTopBar;

	// Same controls as Info::TopBar::createSelectionControls().
	const auto wrap = [&](auto created) {
		created->setDuration(st::infoTopBarDuration);
		return created;
	};
	const auto cancel = wrap(Ui::CreateChild<Ui::FadeWrap<Ui::IconButton>>(
		bar,
		object_ptr<Ui::IconButton>(bar, st.mediaCancel),
		st::infoTopBarScale));
	cancel->entity()->setAccessibleName(
		tr::lng_context_clear_selection(tr::now));
	const auto label = wrap(
		Ui::CreateChild<Ui::FadeWrap<Ui::LabelWithNumbers>>(
			bar,
			object_ptr<Ui::LabelWithNumbers>(
				bar,
				st.title,
				st.titlePosition.y(),
				SelectedText(0)),
			st::infoTopBarScale));
	label->entity()->resize(0, st.height);
	const auto selectAll = wrap(
		Ui::CreateChild<Ui::FadeWrap<Ui::IconButton>>(
			bar,
			object_ptr<Ui::IconButton>(bar, st::ayuSearchSelectAll),
			st::infoTopBarScale));
	selectAll->entity()->setAccessibleName(
		tr::lng_mac_menu_select_all(tr::now));
	const auto download = wrap(
		Ui::CreateChild<Ui::FadeWrap<Ui::IconButton>>(
			bar,
			object_ptr<Ui::IconButton>(bar, st::ayuSearchSelectDownload),
			st::infoTopBarScale));
	download->entity()->setAccessibleName(tr::lng_media_download(tr::now));

	// Same progress line as the Export top bar.
	const auto progress = wrap(
		Ui::CreateChild<Ui::FadeWrap<Ui::FilledSlider>>(
			bar,
			object_ptr<Ui::FilledSlider>(bar, st::mediaPlayerPlayback)));
	progress->setAttribute(Qt::WA_TransparentForMouseEvents);
	progress->entity()->setAttribute(Qt::WA_TransparentForMouseEvents);

	const auto shown = bar->lifetime().make_state<bool>(false);
	selection->stateValue(
	) | rpl::on_next([=](const SearchSelection::State &state) {
		const auto animated = *shown
			? anim::type::normal
			: anim::type::instant;
		label->entity()->setValue(SelectedText(state.count));
		download->toggle(state.count > 0, animated);
		selectAll->toggle(!state.loading, animated);
		progress->toggle(state.loading, animated);
		progress->entity()->setValue(state.progress);
	}, bar->lifetime());

	// Same as Info::TopBar::updateSelectionControlsGeometry(), the label
	// takes the width of the hidden buttons.
	rpl::combine(
		parent->sizeValue(),
		label->entity()->naturalWidthValue(),
		selection->stateValue()
	) | rpl::on_next([=](QSize size, int, const SearchSelection::State &) {
		const auto width = size.width();
		bar->resize(size);
		outer->moveToLeft(0, 0);
		auto right = st.mediaActionsSkip;
		for (const auto button : { download, selectAll }) {
			if (button->toggled()) {
				button->moveToRight(right, 0, width);
				right += button->width();
			}
		}
		cancel->moveToLeft(0, 0, width);
		const auto left = cancel->width();
		label->resizeToNaturalWidth(std::max(width - left - right, 0));
		label->moveToLeft(left, 0, width);
		const auto line = st::mediaPlayerPlayback.fullWidth;
		progress->entity()->resize(width, line);
		progress->moveToLeft(0, size.height() - line, width);
	}, bar->lifetime());

	bar->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		QPainter(bar).fillRect(clip, st.bg);
	}, bar->lifetime());

	cancel->entity()->setClickedCallback([=] {
		selection->close();
	});
	selectAll->entity()->setClickedCallback([=] {
		selection->selectAll();
	});
	download->entity()->setClickedCallback([=] {
		ShowDownloadConfirm(
			controller,
			selection->finalCount(),
			crl::guard(selection, [=](bool includePhotos, QString folder) {
				selection->startDownload(includePhotos, folder);
			}));
	});

	// Explicit exits fade out, the owner destroys the bar after the fade.
	selection->closeRequests(
	) | rpl::on_next([=] {
		outer->hide(anim::type::normal);
	}, bar->lifetime());

	*shown = true;
	outer->raise();
	outer->hide(anim::type::instant);
	outer->show(anim::type::normal);
}

std::unique_ptr<Ui::RpWidget> CreateBatchBar(
		not_null<QWidget*> parent,
		not_null<Window::SessionController*> controller,
		not_null<DownloadBatch*> batch) {
	auto result = std::make_unique<Ui::RpWidget>(parent);
	const auto bar = result.get();
	const auto &st = st::infoTopBar;
	bar->resize(bar->width(), st.height);

	const auto stop = Ui::CreateChild<Ui::AbstractButton>(bar);
	stop->resize(st.mediaCancel.width, st.mediaCancel.height);
	stop->setAccessibleName(tr::lng_export_stop(tr::now));
	stop->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(stop);
		auto hq = PainterHighQualityEnabler(p);
		const auto side = style::ConvertScale(14);
		const auto radius = style::ConvertScale(3);
		p.setPen(Qt::NoPen);
		p.setBrush(st::boxTitleCloseFg);
		p.drawRoundedRect(
			(stop->width() - side) / 2,
			(stop->height() - side) / 2,
			side,
			side,
			radius,
			radius);
	}, stop->lifetime());
	const auto label = Ui::CreateChild<Ui::FlatLabel>(bar, st.title);
	const auto progress = Ui::CreateChild<Ui::FilledSlider>(
		bar,
		st::mediaPlayerPlayback);
	progress->setAttribute(Qt::WA_TransparentForMouseEvents);

	const auto state = bar->lifetime().make_state<DownloadBatch::State>();
	batch->stateValue(
	) | rpl::on_next([=](const DownloadBatch::State &now) {
		*state = now;
		label->setText(BatchText(now));
		progress->setValue(now.progress);
	}, bar->lifetime());

	bar->widthValue(
	) | rpl::on_next([=](int width) {
		const auto left = stop->width();
		const auto right = st.mediaActionsSkip;
		stop->moveToLeft(0, 0, width);
		label->resizeToWidth(std::max(width - left - right, 0));
		label->moveToLeft(left, st.titlePosition.y(), width);
		const auto line = st::mediaPlayerPlayback.fullWidth;
		progress->setGeometry(0, st.height - line, width, line);
	}, bar->lifetime());

	bar->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		QPainter(bar).fillRect(clip, st.bg);
	}, bar->lifetime());

	const auto weak = base::make_weak(batch);
	stop->setClickedCallback([=] {
		controller->show(Ui::MakeConfirmBox({
			.text = StopText(*state),
			.confirmed = [=](Fn<void()> close) {
				if (const auto strong = weak.get()) {
					strong->cancel();
				}
				close();
			},
			.confirmText = tr::lng_export_stop(),
			.cancelText = tr::lng_continue(),
			.confirmStyle = &st::attentionBoxButton,
			.title = tr::ayu_DownloadStopTitle(),
		}));
	});
	return result;
}

} // namespace AyuBulkDownload
