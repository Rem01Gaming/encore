/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.rem01gaming.encore;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.View;

import org.json.JSONArray;
import org.json.JSONObject;

final class OverlayView extends View {

    private static final int LABEL_COLOR = 0xFF9ECAFF;
    private static final int LABEL_SHADOW = Color.BLACK;
    private static final int VALUE_COLOR = 0xFFF2F5F7;
    private static final int VALUE_SHADOW = Color.BLACK;
    private static final int BACKGROUND_COLOR = Color.argb(0xB3, 0x10, 0x14, 0x18);

    private final Paint mLabelPaint = new Paint();
    private final Paint mValuePaint = new Paint();
    private final float mFontHeight;

    private float mLabelW;
    private float mValueW;

    private static final int WIDTH_RESERVE_CHARS = 2;
    private static final int SHRINK_HYSTERESIS_CHARS = 2;
    private final float mCharW;
    private int mReservedValueChars;

    private String[] mLabels = new String[0];
    private String[] mValues = new String[0];
    private boolean mDataAvail;

    OverlayView(Context context) {
        super(context);
        final float density = context.getResources().getDisplayMetrics().density;
        final int paddingPx = Math.round(5 * density);
        setPadding(paddingPx, paddingPx, paddingPx, paddingPx);
        setBackgroundColor(BACKGROUND_COLOR);

        final int textSize = Math.round(12 * density);
        final Typeface mono = Typeface.create("monospace", Typeface.NORMAL);

        mLabelPaint.setAntiAlias(true);
        mLabelPaint.setTypeface(mono);
        mLabelPaint.setTextSize(textSize);
        mLabelPaint.setColor(LABEL_COLOR);
        mLabelPaint.setShadowLayer(5.0f, 0.0f, 0.0f, LABEL_SHADOW);

        mValuePaint.setAntiAlias(true);
        mValuePaint.setTypeface(mono);
        mValuePaint.setTextSize(textSize);
        mValuePaint.setColor(VALUE_COLOR);
        mValuePaint.setShadowLayer(5.0f, 0.0f, 0.0f, VALUE_SHADOW);

        mFontHeight = mValuePaint.descent() - mValuePaint.ascent();
        mCharW = mValuePaint.measureText("0");
    }

    void updateData(String json) {
        try {
            JSONArray rows = new JSONObject(json).optJSONArray("rows");
            final int count = rows != null ? rows.length() : 0;
            String[] labels = new String[count];
            String[] values = new String[count];

            float labelW = 0;
            float valueW = 0;
            for (int i = 0; i < count; i++) {
                JSONObject row = rows.getJSONObject(i);
                labels[i] = row.optString("label", "");
                values[i] = row.optString("value", "");
                labelW = Math.max(labelW, mLabelPaint.measureText(labels[i]));
                valueW = Math.max(valueW, mValuePaint.measureText(values[i]));
            }

            final int valueChars = (int) Math.ceil(valueW / mCharW);
            final int paddedChars = valueChars + WIDTH_RESERVE_CHARS;
            if (paddedChars > mReservedValueChars
                    || valueChars + WIDTH_RESERVE_CHARS
                            <= mReservedValueChars - SHRINK_HYSTERESIS_CHARS) {
                mReservedValueChars = paddedChars;
            }

            final float reservedValueW = mReservedValueChars * mCharW;
            final boolean relayout = count != mLabels.length
                    || labelW != mLabelW || reservedValueW != mValueW;

            mLabels = labels;
            mValues = values;
            mLabelW = labelW;
            mValueW = reservedValueW;
            mDataAvail = true;
            setVisibility(count == 0 ? View.GONE : View.VISIBLE);
            if (relayout) requestLayout();
            invalidate();
        } catch (org.json.JSONException e) {
            android.util.Log.w("EncoreTweaks", "bad overlay json", e);
        }
    }

    @Override
    protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
        int neededWidth = getPaddingLeft() + getPaddingRight()
                + (int) Math.ceil(mLabelW + mValueW);
        int neededHeight = getPaddingTop() + getPaddingBottom()
                + (int) Math.ceil(mFontHeight * mLabels.length);
        setMeasuredDimension(resolveSize(neededWidth, widthMeasureSpec),
                resolveSize(neededHeight, heightMeasureSpec));
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (!mDataAvail) return;

        final float labelLeft = getPaddingLeft();
        final float valueRight = labelLeft + mLabelW + mValueW;
        float y = getPaddingTop() - mValuePaint.ascent();

        for (int i = 0; i < mLabels.length; i++) {
            canvas.drawText(mLabels[i], labelLeft, y, mLabelPaint);
            canvas.drawText(mValues[i], valueRight - mValuePaint.measureText(mValues[i]), y, mValuePaint);
            y += mFontHeight;
        }
    }
}
